/*
 * MC68882 emulator for ticks
 *
 * Copyright (c) 2026 John Scherer
 * SPDX-License-Identifier: MIT
 *
 * The coprocessor interface of an MC68881 or MC68882 wired as an 8 bit
 * peripheral (SIZE low, A0 used), where every byte of every coprocessor
 * interface register (CIR) has a port of its own in a window of 32.
 *
 * Written from the MC68881/MC68882 User's Manual: 7.2 (the registers), 7.4.2
 * and Table 7-7 (response primitives), 7.5.1 (instruction dialogs) and 10.1.3
 * (8 bit port size). Section numbers in the comments are from it.
 *
 * It is strict about the protocol. An access out of turn is reported, and
 * answered with the protocol violation primitive.
 *
 * Arithmetic is C double, where the real one works in 80 bit extended, so
 * results can differ in the last bit. FMOVEM, exceptions, the rounding modes
 * and the time an instruction takes are not modelled.
 *
 * Off unless -fpu <hexbase> is given. It is offered each port before the
 * Am9511, so a window at 0x40 covers the Am9511 at 0x42 and 0x43.
 */

#define _USE_MATH_DEFINES		// needed in MSC to get M_PI and M_E
#include "ticks.h"

#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdint.h>

/* --- enable / configuration ------------------------------------------- */

int      c_fpu_base  = -1;      /* -1 = model disabled; set by -fpu */
int      c_fpu_trace = 0;       /* set by -fputrace */

/* --- CIR offsets, User's Manual Figure 7-2 ----------------------------- */

#define CIR_RESPONSE    0x00    /* 16-bit, read only  */
#define CIR_CONTROL     0x02    /* 16-bit, write only */
#define CIR_SAVE        0x04    /* 16-bit, read only  */
#define CIR_RESTORE     0x06    /* 16-bit, read/write */
#define CIR_OPWORD      0x08    /* 16-bit, write only, unused by the FPCP */
#define CIR_COMMAND     0x0A    /* 16-bit, write only */
#define CIR_CONDITION   0x0E    /* 16-bit, write only */
#define CIR_OPERAND     0x10    /* 32-bit, read/write */
#define CIR_REGSELECT   0x14    /* 16-bit, read only  */
#define CIR_INSTADDR    0x18    /* 32-bit, write only */
#define CIR_OPERADDR    0x1C    /* 32-bit, not implemented by the FPCP */

/* --- response primitives, Table 7-7 ------------------------------------ */
/* Null: function 01000, bit 8 = IA, bit 1 = PF (1 = idle), bit 0 = TF.    */
#define PRIM_NULL_IDLE      0x0802  /* CA=0 PC=0 IA=0 PF=1: idle, nothing expected */
#define PRIM_NULL_BUSY      0x8900  /* CA=1 PC=0 IA=1 PF=0: come again, 7.2.6      */

/* The answer to a conditional predicate is a null primitive with TF, bit 0,
 * carrying the result (7.2.7).
 *
 * This is not the idle null: Table 7-3 lists it with PF clear, and a real chip
 * answers 0x0801 to the first read after a true predicate and 0x0802 to the
 * second. A program that polls for idle first loses the answer. */
#define PRIM_NULL_COND      0x0800  /* CA=0 PC=0 IA=0 PF=0, TF in bit 0 */

/* --- FPSR condition code byte, bits 31-24 ------------------------------ */
/* NAN bit 24, I bit 25, Z bit 26, N bit 27. Every operation that produces a
 * floating-point result writes this byte, not only FCMP and FTST, which is
 * why a conditional test has to follow its comparison immediately. */
#define CC_MASK             0x0f000000u
#define CC_NAN              0x01000000u
#define CC_I                0x02000000u
#define CC_Z                0x04000000u
#define CC_N                0x08000000u

/* FPSR exception status byte, bits 15-8. Only BSUN is modelled. */
#define EXC_BSUN            0x00008000u

/* Evaluate <ea> and transfer data. Bit 15 CA, 14 PC, 13 DR, 12-11 primitive,
 * 10-8 valid <ea> class, 7-0 length in bytes. The MC68882 answers single,
 * double and extended with CA=0 where the MC68881 uses CA=1 (7.5.1.2).     */
#define PRIM_XFER_IN_SINGLE     0x1504
#define PRIM_XFER_IN_DOUBLE     0x1608
#define PRIM_XFER_IN_EXTENDED   0x160C
#define PRIM_XFER_OUT_SINGLE    0x3104
#define PRIM_XFER_OUT_DOUBLE    0x3208
#define PRIM_XFER_OUT_EXTENDED  0x320C
/* MC68881-style CA=1 forms, used for the integer formats. */
#define PRIM_XFER_IN_BYTE       0x9501
#define PRIM_XFER_IN_WORD       0x9502
#define PRIM_XFER_IN_LONG       0x9504
#define PRIM_XFER_OUT_BYTE      0xB101
#define PRIM_XFER_OUT_WORD      0xB102
#define PRIM_XFER_OUT_LONG      0xB104

/* Take mid-instruction exception, parameter = vector number. */
#define PRIM_VIOLATION      0x1D0D  /* vector 13, coprocessor protocol violation */

/* --- state ------------------------------------------------------------- */

typedef enum {
    ST_RESET = 0,   /* after power-up or abort, before any command        */
    ST_IDLE,        /* ready for a command                                */
    ST_CMD,         /* command latched, first response read not yet done  */
    ST_XFER_IN,     /* expecting operand CIR writes                       */
    ST_XFER_OUT,    /* expecting operand CIR reads                        */
    ST_SAVE_XFER,   /* FSAVE: expecting operand CIR reads of the frame     */
    ST_REST_FMT,    /* FRESTORE: format word written, read-back due        */
    ST_REST_XFER,   /* FRESTORE: expecting operand CIR writes of the frame */
    ST_VIOLATION    /* protocol violation, awaiting an abort              */
} fpu_st;

static const char *st_name[] = {
    "reset", "idle", "command-latched", "transfer-in", "transfer-out",
    "save-transfer", "restore-format", "restore-transfer", "violation"
};

static fpu_st   state;
static double   fp[8];              /* FP0-FP7 */
static uint32_t fpcr, fpsr;

static uint16_t response;           /* what the response CIR reads back */
static uint16_t command;            /* latched command word */
static uint8_t  cmd_hi;             /* MSB seen, waiting for LSB */
static uint8_t  cond_hi;
static int      cond_answer_pending;  /* the conditional answer is read once */
static int      in_abort_window;    /* 7.2.2: command write .. last CIR access */

static uint8_t  opbuf[12];          /* operand staging, MSB first */
static int      opn;                /* bytes transferred so far */
static int      oplen;              /* bytes the current primitive asked for */

/* decoded from the latched command word */
static int      opclass, fmt, dreg, opmode;

static unsigned long viol_count, abort_count, odd_abort_count, bsun_count;
static unsigned long unmodelled_count;  /* instructions this model cannot do */
static unsigned long save_count, restore_count, notready_count;

/* --- FSAVE and FRESTORE ------------------------------------------------
 * The format words are 4.x's five values: $0018 save a null frame, $0118
 * not ready come again, $0218 illegal take a format exception, $XX18 save
 * an idle frame and $XXB4 save a busy frame, where XX is the version number
 * and the low byte is the size of the internal state. 6.4.2 says the frame
 * in memory is that many bytes plus a four byte header, whose first word is
 * the format word and whose second is reserved for alignment. The MC68882's
 * idle and busy frames each carry 32 bytes more than the MC68881's, so the
 * sizes are $38 and $D4 where the MC68881 has $18 and $B4. A driver must
 * take the size from the format word rather than assume either chip.
 *
 * 7.2.3 and 7.2.4 give the sequence. FSAVE: read the Save CIR, and after an
 * idle or busy format word the next access is to the Operand CIR, which
 * carries the frame. FRESTORE: write the format word to the Restore CIR,
 * read it back to see it accepted, then the Operand CIR again.
 *
 * Two things here are the model's own and not the chip's:
 *
 * The frame's 56 bytes are opaque. This does not model the real layout at
 * all, and nothing in the frame corresponds to a register. What it does
 * instead is keep its own snapshot of the registers alongside, keyed to the
 * frame's first four bytes, so a save followed by a restore really does put
 * the context back and a driver that garbles the frame is caught by the
 * mismatch. What this cannot test is any code that reads or edits a frame's
 * contents.
 *
 * Every FSAVE answers not-ready exactly once before the idle frame. A real
 * chip uses that to finish an internal operation, and this model has none,
 * so strictly it would never send one. It sends one anyway so the driver's
 * retry path is exercised on every run rather than never. */
#define FMT_VERSION     0x1F        /* a plausible MC68882 revision; the
                                       real number is whatever the chip in
                                       the socket reports */
#define FRAME_IDLE_SIZE 0x38        /* 56 bytes of internal state, so a 60
                                       byte frame with its header */
#define FMT_NULL        0x0018
#define FMT_NOTREADY    0x0118
#define FMT_ILLEGAL     0x0218
#define FMT_IDLE        ((FMT_VERSION << 8) | FRAME_IDLE_SIZE)

static uint8_t  frame[256];         /* the frame being transferred */
static int      frn, frlen;         /* bytes done, bytes in the transfer */
static uint8_t  fmt_hi;             /* FRESTORE: MSB seen, LSB awaited */
static uint16_t rest_fmt;           /* the format word being verified */
static uint16_t save_fmt;           /* the one FSAVE is handing back */
static int      save_asked;         /* not-ready already sent this FSAVE */
static int      ctx_valid;          /* a snapshot exists */
static double   ctx_fp[8];          /* and this is it */
static uint32_t ctx_fpcr, ctx_fpsr;
static uint8_t  ctx_key[4];         /* the frame bytes that identify it */
static uint8_t  saved_frame[256];   /* exactly what the last FSAVE handed out */
static int      saved_len;          /* and how much of it */
static int      frame_stale = 1;    /* the internal state has changed since
                                     * the last frame was built, so the next
                                     * FSAVE hands out new bytes. On the real
                                     * chip the state only moves when an
                                     * instruction runs: save it twice with
                                     * nothing in between and the same bytes
                                     * come back, which is measured and is
                                     * what makes a round-trip check mean
                                     * anything. */
static int      state_touched;      /* anything done since reset or a null
                                       restore? if not, FSAVE is null */

/* --- helpers ----------------------------------------------------------- */

#define TRACE(...) do { if (c_fpu_trace) { \
        fprintf(stderr, "[68882] " __VA_ARGS__); fputc('\n', stderr); } } while (0)

static void set_state(fpu_st s)
{
    if (s != state) TRACE("state %s -> %s", st_name[state], st_name[s]);
    state = s;
}

static void violation(const char *why)
{
    viol_count++;
    fprintf(stderr, "[68882] PROTOCOL VIOLATION: %s (state %s)\n", why, st_name[state]);
    response = PRIM_VIOLATION;
    set_state(ST_VIOLATION);
}

void mc68882_reset(void)
{
    int i;
    for (i = 0; i < 8; i++) fp[i] = 0.0;
    fpcr = fpsr = 0;
    response = PRIM_NULL_IDLE;
    command = 0; cmd_hi = cond_hi = 0; cond_answer_pending = 0;
    opn = oplen = 0;
    in_abort_window = 0;
    frn = frlen = 0;
    fmt_hi = 0; rest_fmt = 0; save_fmt = 0;
    save_asked = 0;
    ctx_valid = 0;
    saved_len = 0;
    state_touched = 0; frame_stale = 1;
    save_count = restore_count = notready_count = 0;
    state = ST_RESET;
}

/* Bytes per source-specifier format, Table 4-x: 000 long, 001 single,
 * 010 extended, 011 packed, 100 word, 101 double, 110 byte, 111 FMOVECR. */
static int fmt_len(int f)
{
    switch (f) {
    case 0: return 4;   /* long word integer      */
    case 1: return 4;   /* single precision       */
    case 2: return 12;  /* extended precision     */
    case 3: return 12;  /* packed decimal         */
    case 4: return 2;   /* word integer           */
    case 5: return 8;   /* double precision       */
    case 6: return 1;   /* byte integer           */
    default: return 0;  /* 111 is FMOVECR, no operand */
    }
}

static const char *fmt_name(int f)
{
    static const char *n[] = { "long", "single", "extended", "packed",
                               "word", "double", "byte", "FMOVECR" };
    return n[f & 7];
}

static uint16_t xfer_primitive(int f, int to_fpu)
{
    switch (f) {
    case 1: return to_fpu ? PRIM_XFER_IN_SINGLE   : PRIM_XFER_OUT_SINGLE;
    case 5: return to_fpu ? PRIM_XFER_IN_DOUBLE   : PRIM_XFER_OUT_DOUBLE;
    case 2: return to_fpu ? PRIM_XFER_IN_EXTENDED : PRIM_XFER_OUT_EXTENDED;
    case 0: return to_fpu ? PRIM_XFER_IN_LONG     : PRIM_XFER_OUT_LONG;
    case 4: return to_fpu ? PRIM_XFER_IN_WORD     : PRIM_XFER_OUT_WORD;
    case 6: return to_fpu ? PRIM_XFER_IN_BYTE     : PRIM_XFER_OUT_BYTE;
    default: return PRIM_NULL_IDLE;
    }
}

/* --- operand conversion ------------------------------------------------ */

static double operand_to_double(int f)
{
    uint64_t bits = 0;
    uint32_t w32 = 0;
    int i;

    switch (f) {
    case 5:                                  /* IEEE-754 double, MSB first */
        for (i = 0; i < 8; i++) bits = (bits << 8) | opbuf[i];
        { double d; memcpy(&d, &bits, 8); return d; }
    case 1:                                  /* IEEE-754 single            */
        for (i = 0; i < 4; i++) w32 = (w32 << 8) | opbuf[i];
        { float ff; memcpy(&ff, &w32, 4); return (double)ff; }
    case 0:                                  /* long word integer          */
        for (i = 0; i < 4; i++) w32 = (w32 << 8) | opbuf[i];
        return (double)(int32_t)w32;
    case 4:                                  /* word integer               */
        return (double)(int16_t)((opbuf[0] << 8) | opbuf[1]);
    case 6:                                  /* byte integer               */
        return (double)(int8_t)opbuf[0];
    case 2: {                                /* extended precision, 96-bit */
        /* 15-bit exponent with bias 16383, explicit integer bit, and a
         * 16-bit gap between the exponent word and the mantissa.          */
        int sign = opbuf[0] >> 7;
        int exp  = ((opbuf[0] & 0x7f) << 8) | opbuf[1];
        uint64_t mant = 0;
        for (i = 4; i < 12; i++) mant = (mant << 8) | opbuf[i];
        if (exp == 0 && mant == 0) return sign ? -0.0 : 0.0;
        { double v = ldexp((double)mant, exp - 16383 - 63);
          return sign ? -v : v; }
    }
    default:
        return 0.0;
    }
}

/* FMOVE to an integer rounds to nearest, and answers the nearest it can hold
 * to a number that is out of range. A NaN gives the top bits of its mantissa. */
static uint32_t double_to_int(double v, int bits)
{
    double limit = ldexp(1.0, bits - 1);

    if (isnan(v)) return 0xffffffffu;
    v = rint(v);
    if (v >= limit) v = limit - 1.0;
    if (v < -limit) v = -limit;
    return (uint32_t)(int32_t)v;
}

static void double_to_operand(double v, int f)
{
    uint64_t bits;
    uint32_t w32;
    int i;

    memset(opbuf, 0, sizeof opbuf);
    switch (f) {
    case 5:
        memcpy(&bits, &v, 8);
        for (i = 7; i >= 0; i--) { opbuf[i] = bits & 0xff; bits >>= 8; }
        break;
    case 1: {
        float ff = (float)v;
        memcpy(&w32, &ff, 4);
        for (i = 3; i >= 0; i--) { opbuf[i] = w32 & 0xff; w32 >>= 8; }
        break;
    }
    case 0:
        w32 = double_to_int(v, 32);
        for (i = 3; i >= 0; i--) { opbuf[i] = w32 & 0xff; w32 >>= 8; }
        break;
    case 4:
        w32 = double_to_int(v, 16);
        opbuf[0] = (w32 >> 8) & 0xff; opbuf[1] = w32 & 0xff;
        break;
    case 6:
        opbuf[0] = double_to_int(v, 8) & 0xff;
        break;
    case 2: {
        int sign = 0, exp2;
        double m;
        uint64_t mant;
        if (v < 0 || (v == 0.0 && signbit(v))) { sign = 1; v = -v; }
        if (v == 0.0) break;
        m = frexp(v, &exp2);            /* v = m * 2^exp2, 0.5 <= m < 1 */
        mant = (uint64_t)ldexp(m, 64);  /* explicit integer bit at bit 63 */
        exp2 = exp2 - 1 + 16383;
        opbuf[0] = (sign << 7) | ((exp2 >> 8) & 0x7f);
        opbuf[1] = exp2 & 0xff;
        for (i = 11; i >= 4; i--) { opbuf[i] = mant & 0xff; mant >>= 8; }
        break;
    }
    default:
        break;
    }
}

/* --- condition codes --------------------------------------------------- */

/* Set the condition codes from a result that has just been written to a
 * register. N is the sign bit, so a negative zero sets both N and Z. */
static void set_cc(double v)
{
    fpsr &= ~CC_MASK;
    if (isnan(v)) { fpsr |= CC_NAN; return; }
    if (v == 0.0)  fpsr |= CC_Z;
    if (signbit(v)) fpsr |= CC_N;
    if (isinf(v))  fpsr |= CC_I;
}

/* Set the condition codes from a comparison rather than from a stored
 * result, which is what FCMP does: the difference is computed and thrown
 * away and only the codes are kept. An unordered comparison sets NAN and
 * leaves N and Z clear, which is what makes the IEEE nonaware
 * predicates signal. The I bit's rule for mixed infinities is a reading, not a
 * quotation; no conditional predicate reads I, so it changes no answer. */
static void set_cc_compare(double a, double b)
{
    fpsr &= ~CC_MASK;
    if (isnan(a) || isnan(b)) { fpsr |= CC_NAN; return; }
    if (a == b) fpsr |= CC_Z;
    if (a <  b) fpsr |= CC_N;
    if (isinf(a) != isinf(b)) fpsr |= CC_I;
}

/* The 32 conditional predicates, as boolean expressions over the condition
 * code bits N, Z and NAN. Every equation here is checked against the
 * User's Manual tables in 4.4.1 and 4.4.2, which also give the encodings.
 * The IEEE aware set $00-$0F (4.4.2) and the IEEE nonaware set $10-$1F
 * (4.4.1) share these expressions exactly; the nonaware set differs only in
 * signalling BSUN when the comparison was unordered, which the caller
 * handles. The names read backwards until you see why: code that is aware
 * of unordered results wants a defined answer, code that is not wants an
 * exception. */
static int predicate_true(int pred, int n, int z, int nan)
{
    switch (pred & 0x0f) {
    case 0x0: return 0;                     /* F   / SF   false            */
    case 0x1: return z;                     /* EQ  / SEQ  equal            */
    case 0x2: return !(nan || z || n);      /* OGT / GT   greater          */
    case 0x3: return z || !(nan || n);      /* OGE / GE   greater or equal */
    case 0x4: return n && !(nan || z);      /* OLT / LT   less             */
    case 0x5: return z || (n && !nan);      /* OLE / LE   less or equal    */
    case 0x6: return !(nan || z);           /* OGL / GL   greater or less  */
    case 0x7: return !nan;                  /* OR  / GLE  ordered          */
    case 0x8: return nan;                   /* UN  / NGLE unordered        */
    case 0x9: return nan || z;              /* UEQ / NGL                   */
    case 0xa: return nan || !(n || z);      /* UGT / NLE                   */
    case 0xb: return nan || z || !n;        /* UGE / NLT                   */
    case 0xc: return nan || (n && !z);      /* ULT / NGE                   */
    case 0xd: return nan || z || n;         /* ULE / NGT                   */
    case 0xe: return !z;                    /* NE  / SNE  not equal        */
    default:  return 1;                     /* T   / ST   true             */
    }
}

/* lo[] is the aware set $00-$0F, hi[] the nonaware set $10-$1F. */
static const char *pred_name(int pred)
{
    static const char *lo[16] = {
        "F", "EQ", "OGT", "OGE", "OLT", "OLE", "OGL", "OR",
        "UN", "UEQ", "UGT", "UGE", "ULT", "ULE", "NE", "T"
    };
    static const char *hi[16] = {
        "SF", "SEQ", "GT", "GE", "LT", "LE", "GL", "GLE",
        "NGLE", "NGL", "NLE", "NLT", "NGE", "NGT", "SNE", "ST"
    };
    return (pred & 0x10) ? hi[pred & 0x0f] : lo[pred & 0x0f];
}

/* --- arithmetic -------------------------------------------------------- */

/* FMOVECR offsets, User's Manual Table 4-x (ROM constants). */
static double movecr(int off)
{
    switch (off) {
    case 0x00: return M_PI;
    case 0x0B: return log10(2.0);
    case 0x0C: return M_E;
    case 0x0D: return log2(M_E);
    case 0x0E: return log10(M_E);
    case 0x0F: return 0.0;
    case 0x30: return log(2.0);
    case 0x31: return log(10.0);
    case 0x32: return 1.0;
    case 0x33: return 1.0e1;
    case 0x34: return 1.0e2;
    case 0x35: return 1.0e4;
    case 0x36: return 1.0e8;
    case 0x37: return 1.0e16;
    case 0x38: return 1.0e32;
    case 0x39: return 1.0e64;
    case 0x3A: return 1.0e128;
    case 0x3B: return 1.0e256;
    default:
        fprintf(stderr, "[68882] FMOVECR offset $%02X is not a defined constant\n", off);
        return 0.0;
    }
}

static double fgetexp(double s)
{
    if (isinf(s)) return NAN;
    return s == 0.0 || isnan(s) ? s : logb(s);
}

static double fgetman(double s)
{
    if (isinf(s)) return NAN;
    return s == 0.0 || isnan(s) ? s : scalbn(s, -ilogb(s));
}

/* The scale is chopped to an integer first */
static double fscale(double v, double s)
{
    if (isnan(v) || isnan(s) || isinf(s)) return NAN;
    if (s > 65536.0) s = 65536.0;
    if (s < -65536.0) s = -65536.0;
    return scalbn(v, (int)s);
}

/* Apply opmode to destination register d with source value s. */
static void arith(int d, double s)
{
    switch (opmode) {
    case 0x00: fp[d] = s; break;                            /* FMOVE   */
    case 0x01: fp[d] = rint(s); break;                      /* FINT    */
    case 0x02: fp[d] = sinh(s); break;                      /* FSINH   */
    case 0x03: fp[d] = trunc(s); break;                     /* FINTRZ  */
    case 0x04: fp[d] = sqrt(s); break;                      /* FSQRT   */
    case 0x06: fp[d] = log1p(s); break;                     /* FLOGNP1 */
    case 0x08: fp[d] = expm1(s); break;                     /* FETOXM1 */
    case 0x09: fp[d] = tanh(s); break;                      /* FTANH   */
    case 0x0A: fp[d] = atan(s); break;                      /* FATAN   */
    case 0x0C: fp[d] = asin(s); break;                      /* FASIN   */
    case 0x0D: fp[d] = atanh(s); break;                      /* FATANH  */
    case 0x0E: fp[d] = sin(s); break;                       /* FSIN    */
    case 0x0F: fp[d] = tan(s); break;                       /* FTAN    */
    case 0x10: fp[d] = exp(s); break;                       /* FETOX   */
    case 0x11: fp[d] = pow(2.0, s); break;                  /* FTWOTOX */
    case 0x12: fp[d] = pow(10.0, s); break;                 /* FTENTOX */
    case 0x14: fp[d] = log(s); break;                       /* FLOGN   */
    case 0x15: fp[d] = log10(s); break;                     /* FLOG10  */
    case 0x16: fp[d] = log2(s); break;                      /* FLOG2   */
    case 0x18: fp[d] = fabs(s); break;                      /* FABS    */
    case 0x19: fp[d] = cosh(s); break;                      /* FCOSH   */
    case 0x1A: fp[d] = -s; break;                           /* FNEG    */
    case 0x1C: fp[d] = acos(s); break;                      /* FACOS   */
    case 0x1D: fp[d] = cos(s); break;                       /* FCOS    */
    case 0x1E: fp[d] = fgetexp(s); break;                   /* FGETEXP */
    case 0x1F: fp[d] = fgetman(s); break;                   /* FGETMAN */
    case 0x20: fp[d] = fp[d] / s; break;                    /* FDIV    */
    case 0x21: fp[d] = fmod(fp[d], s); break;               /* FMOD    */
    case 0x22: fp[d] = fp[d] + s; break;                    /* FADD    */
    case 0x23: fp[d] = fp[d] * s; break;                    /* FMUL    */
    case 0x24: fp[d] = (float)(fp[d] / s); break;           /* FSGLDIV */
    case 0x25: fp[d] = remainder(fp[d], s); break;          /* FREM    */
    case 0x26: fp[d] = fscale(fp[d], s); break;             /* FSCALE  */
    case 0x27: fp[d] = (float)(fp[d] * s); break;           /* FSGLMUL */
    case 0x28: fp[d] = fp[d] - s; break;                    /* FSUB    */
    case 0x38:                                              /* FCMP: codes only */
        set_cc_compare(fp[d], s);
        return;
    case 0x3A:                                              /* FTST: codes only */
        set_cc(s);
        return;
    default:
        if ((opmode & 0x78) == 0x30) {                      /* FSINCOS FPc:FPs */
            int c = opmode & 7;
            fp[c] = cos(s);
            fp[d] = sin(s);
        } else {
            fprintf(stderr, "[68882] opmode $%02X is not modelled; "
                            "FP%d is a NaN\n", opmode, d);
            unmodelled_count++;
            fp[d] = NAN;
        }
        break;
    }

    /* Every operation that writes a floating-point result writes the
     * condition code byte too (4.x). FCMP and FTST returned above: they set
     * the codes themselves and leave no result behind. This is why a
     * conditional test must come straight after its comparison, with no
     * arithmetic in between. */
    set_cc(fp[d]);
}

/* --- command dispatch -------------------------------------------------- */

static void start_command(void)
{
    opclass = (command >> 13) & 7;
    fmt     = (command >> 10) & 7;
    dreg    = (command >>  7) & 7;
    opmode  =  command & 0x7f;

    in_abort_window = 1;
    opn = 0;

    /* For opclass 000 the middle field is a source register, not a format,
     * so naming it as a format turns the trace into nonsense. */
    if (opclass == 0)
        TRACE("command $%04X: opclass 0 register to register, FP%d -> FP%d, "
              "opmode $%02X", command, fmt, dreg, opmode);
    else
        TRACE("command $%04X: opclass %d, %s, FP%d, opmode $%02X",
              command, opclass, fmt_name(fmt), dreg, opmode);

    switch (opclass) {
    case 0:     /* 000 register to register, 7.5.1.1 */
        arith(dreg, fp[fmt & 7]);
        response = PRIM_NULL_IDLE;
        set_state(ST_IDLE);
        in_abort_window = 0;
        break;

    case 2:     /* 010 external to register, 7.5.1.2 */
        if (fmt == 7) {                 /* FMOVECR, no external operand */
            fp[dreg] = movecr(opmode);
            response = PRIM_NULL_IDLE;
            set_state(ST_IDLE);
            in_abort_window = 0;
        } else {
            oplen = fmt_len(fmt);
            response = xfer_primitive(fmt, 1);
            set_state(ST_CMD);
        }
        break;

    case 3:     /* 011 register to external, 7.5.1.3 */
        oplen = fmt_len(fmt);
        double_to_operand(fp[dreg], fmt);
        response = xfer_primitive(fmt, 0);
        set_state(ST_CMD);
        break;

    default:
        fprintf(stderr, "[68882] opclass %d (command $%04X) is not modelled\n",
                opclass, command);
        unmodelled_count++;
        response = PRIM_NULL_IDLE;
        set_state(ST_IDLE);
        break;
    }
}

/* The first read of the response CIR after a command write is what actually
 * starts the instruction (7.2.1), and reading a transfer primitive is what
 * arms the operand CIR. Reading the primitive also discards it: the FPCP
 * changes the encoding to null so that a main processor which is not an
 * MC68020 does not see the request twice (7.4.2.2). */
/* The FPCP hands the state frame OUT highest long word first (6.4.3), because
 * a 68020 saves with -(An) and so stores it walking down memory, while an
 * FRESTORE takes "the long word at the lowest address" first (6.4.4). frame[]
 * here holds the canonical layout of Figure 6-5, lowest long word first, so a
 * save serves byte k from the long word (n-1-k/4) and a restore takes its
 * bytes straight.
 *
 * A real chip does the same: save, restore and save again without reversing
 * the order, and the second frame comes back with its long words reversed. */
static int save_order(int k, int len)
{
    int lw, nlw;
    if (len & 3) return k;              /* not whole long words: as-is */
    lw = k >> 2; nlw = len >> 2;
    return ((nlw - 1 - lw) << 2) | (k & 3);
}

static void response_was_read(void)
{
    if (cond_answer_pending) {      /* the conditional answer is presented once */
        cond_answer_pending = 0;
        response = PRIM_NULL_IDLE;
        return;
    }
    if (state != ST_CMD) return;

    /* Measured on a real chip: once the request has been read it answers come
     * again until the last byte of an operand has gone in, but it answers
     * idle straight away when it has an operand to give. */
    if (opclass == 2) {
        set_state(ST_XFER_IN);
        response = PRIM_NULL_BUSY;
    } else if (opclass == 3) {
        set_state(ST_XFER_OUT);
        response = PRIM_NULL_IDLE;
    }
    opn = 0;
}

static void operand_transfer_done(void)
{
    if (state == ST_XFER_IN) {
        double s = operand_to_double(fmt);
        TRACE("operand in complete: %d bytes, value %.17g", oplen, s);
        arith(dreg, s);
    } else {
        TRACE("operand out complete: %d bytes", oplen);
    }
    response = PRIM_NULL_IDLE;
    set_state(ST_IDLE);
    in_abort_window = 0;
    opn = 0;
}

/* --- port interface ---------------------------------------------------- */

int mc68882_out(int port, int value)
{
    int off;

    if (c_fpu_base < 0) return -1;
    off = (port & 0xff) - c_fpu_base;
    if (off < 0 || off > 0x1f) return -1;

    TRACE("write $%02X <- $%02X  (CIR offset $%02X)", port & 0xff, value & 0xff, off);

    switch (off) {
    case CIR_CONTROL:               /* MSB: XA and AB live in the LSB */
        break;
    case CIR_CONTROL + 1:
        if (value & 0x01) {         /* AB */
            abort_count++;
            if (!in_abort_window) {
                odd_abort_count++;
                fprintf(stderr, "[68882] abort written outside the abort window "
                        "(state %s). The MC68881 accepts this; on the MC68882 "
                        "7.2.2 calls the result undefined.\n", st_name[state]);
            }
            TRACE("abort");
            response = PRIM_NULL_IDLE;
            set_state(ST_IDLE);
            in_abort_window = 0;
            opn = 0;
        }
        if (value & 0x02) {         /* XA */
            TRACE("exception acknowledge");
        }
        break;

    case CIR_COMMAND:
        if (state == ST_CMD || state == ST_XFER_IN || state == ST_XFER_OUT) {
            violation("command CIR written during an instruction dialog");
            break;
        }
        cmd_hi = value & 0xff;
        break;
    case CIR_COMMAND + 1:
        if (state == ST_VIOLATION) {
            violation("command CIR written while awaiting an abort");
            break;
        }
        if (state == ST_SAVE_XFER || state == ST_REST_XFER ||
            state == ST_REST_FMT) {
            violation("command CIR written in the middle of a state frame "
                      "transfer: the frame was left part done");
            break;
        }
        command = (cmd_hi << 8) | (value & 0xff);
        state_touched = 1;      /* so the next FSAVE is not a null frame */
        frame_stale = 1;        /* and the state it saves has moved on */
        start_command();
        break;

    case CIR_CONDITION:
        cond_hi = value & 0xff;
        break;
    case CIR_CONDITION + 1: {
        /* 7.2.7: evaluate the predicate against the condition codes the last
         * operation left in the FPSR, and answer a null primitive with the
         * result in TF. The predicate is six bits. */
        int pred, n, z, nan, tf;

        if (state == ST_CMD || state == ST_XFER_IN || state == ST_XFER_OUT) {
            violation("condition CIR written during an instruction dialog");
            break;
        }
        pred = ((cond_hi << 8) | (value & 0xff)) & 0x3f;
        n    = (fpsr & CC_N)   ? 1 : 0;
        z    = (fpsr & CC_Z)   ? 1 : 0;
        nan  = (fpsr & CC_NAN) ? 1 : 0;
        tf   = predicate_true(pred, n, z, nan);

        if ((pred & 0x10) && nan) {
            /* An IEEE nonaware predicate on an unordered comparison
             * signals BSUN. With the FPCR exception enables clear, which is what
             * most programs rely on, the FPCP sets the bit and
             * carries on; with the enable set it would answer a
             * pre-instruction exception here instead. Counted so that a
             * driver which reaches for the nonaware set where a NaN can arise
             * is visible in the summary rather than silent. */
            bsun_count++;
            fpsr |= EXC_BSUN;
        }

        TRACE("condition predicate $%02X %s with N=%d Z=%d NAN=%d -> %s%s",
              pred, pred_name(pred), n, z, nan, tf ? "true" : "false",
              ((pred & 0x10) && nan) ? ", BSUN set" : "");
        response = PRIM_NULL_COND | (tf ? 1 : 0);
        cond_answer_pending = 1;
        set_state(ST_IDLE);
        in_abort_window = 0;
        break;
    }

    case CIR_OPERAND: case CIR_OPERAND + 1:
    case CIR_OPERAND + 2: case CIR_OPERAND + 3:
        if (state == ST_REST_XFER) {        /* FRESTORE's frame, 7.2.4 */
            if (frn >= frlen) {
                violation("operand CIR written past the end of the state frame");
                break;
            }
            if (off != CIR_OPERAND + (frn & 3)) {
                violation("state frame byte written to the wrong port of the four");
                break;
            }
            frame[frn++] = (uint8_t)(value & 0xff);
            if (frn == frlen) {
                int i, bad = -1;
                if (!ctx_valid || saved_len != frlen) {
                    bad = 0;
                } else {
                    for (i = 0; i < frlen; i++)
                        if (frame[i] != saved_frame[i]) { bad = i; break; }
                }
                if (bad < 0) {
                    /* 6.4.5: FRESTORE puts back the user INVISIBLE state
                     * only. FP0 to FP7, the FPCR and the FPSR belong to
                     * FMOVEM and are left exactly as they were. A real chip does
                     * not bring FP0 back either. */
                    for (i = 0; i < frlen; i++) saved_frame[i] = frame[i];
                    saved_len = frlen;
                    frame_stale = 0;    /* the state is now what was restored */
                    TRACE("FRESTORE: %d byte frame accepted; FP0-FP7, FPCR "
                          "and FPSR left alone, as 6.4.5 requires", frlen);
                } else {
                    /* The frame's contents are this model's own and mean
                     * nothing to a real chip, so the only check worth making
                     * is that every byte comes back exactly as it went out.
                     * That catches the faults that matter: a driver that read
                     * a short frame and restored whatever was left in the
                     * buffer, one that let a byte change in between, and one
                     * that moved the bytes in the wrong order. */
                    char why[200];
                    int at = (bad < frlen) ? bad : 0;
                    snprintf(why, sizeof why,
                             "the restored frame does not match the one saved: "
                             "byte %d is $%02X, was $%02X (saved %d bytes, "
                             "restoring %d)", at, frame[at],
                             at < saved_len ? saved_frame[at] : 0,
                             saved_len, frlen);
                    violation(why);
                }
                restore_count++;
                state_touched = 1;
                set_state(ST_IDLE);
                response = PRIM_NULL_IDLE;
            }
            break;
        }
        if (state != ST_XFER_IN) {
            violation("operand CIR written when no transfer-to-FPCP primitive was outstanding");
            break;
        }
        if (opn >= oplen) {
            violation("operand CIR written past the length the primitive asked for");
            break;
        }
        if (off != CIR_OPERAND + (opn & 3)) {
            /* In an 8-bit port every byte of the 32-bit Operand CIR has its
             * own address (10.1.3), so the bytes of an operand go to offsets
             * $10, $11, $12, $13 and then round again. A driver that wrote
             * them all to one port, or started a group at the wrong offset,
             * would transfer the right bytes in the wrong places. */
            violation("operand CIR byte written to the wrong port of the four");
            break;
        }
        opbuf[opn++] = value & 0xff;
        if (opn == oplen) operand_transfer_done();
        break;

    case CIR_OPWORD: case CIR_OPWORD + 1:
        /* 7.2.5: ignored, and never a protocol violation. */
        break;

    case CIR_INSTADDR: case CIR_INSTADDR + 1:
    case CIR_INSTADDR + 2: case CIR_INSTADDR + 3:
        /* 7.2.10: accepted at any time. Required only when a primitive had
         * PC set, which this model never does because it does not enable
         * arithmetic exceptions. */
        break;

    case CIR_RESTORE:
        fmt_hi = (uint8_t)(value & 0xff);
        break;
    case CIR_RESTORE + 1: {
        /* 7.2.4: writing the format word stops anything executing and the
         * main processor must then read the CIR back for the verdict. */
        uint16_t f = (uint16_t)((fmt_hi << 8) | (value & 0xff));
        rest_fmt = f;
        if ((f >> 8) == 0x00) {                 /* a null frame */
            rest_fmt = FMT_NULL;
            TRACE("FRESTORE: null frame accepted, back to the reset state");
        } else if (f == FMT_IDLE) {
            TRACE("FRESTORE: idle frame accepted, %d bytes to come",
                  FRAME_IDLE_SIZE);
        } else {
            rest_fmt = FMT_ILLEGAL;
            TRACE("FRESTORE: format word $%04X rejected", f);
        }
        set_state(ST_REST_FMT);
        break;
    }

    default:
        break;
    }
    return 0;
}

int mc68882_in(int port)
{
    int off, v;

    if (c_fpu_base < 0) return -1;
    off = (port & 0xff) - c_fpu_base;
    if (off < 0 || off > 0x1f) return -1;

    switch (off) {
    case CIR_RESPONSE:
        v = (response >> 8) & 0xff;
        break;
    case CIR_RESPONSE + 1:
        v = response & 0xff;
        /* The whole 16-bit primitive has now been seen. In an 8-bit port
         * every byte is addressed separately (10.1.3), so the model takes
         * the read of the low byte as the point at which the primitive has
         * been delivered. The manual does not say this outright; it is the
         * reading that matches a main processor which always reads both
         * bytes, and it is worth confirming on hardware. */
        response_was_read();
        break;

    case CIR_OPERAND: case CIR_OPERAND + 1:
    case CIR_OPERAND + 2: case CIR_OPERAND + 3:
        if (state == ST_SAVE_XFER) {        /* FSAVE's frame, 7.2.3 */
            if (frn >= frlen) {
                violation("operand CIR read past the end of the state frame");
                v = 0xff;
                break;
            }
            if (off != CIR_OPERAND + (frn & 3)) {
                violation("state frame byte read from the wrong port of the four");
                v = 0xff;
                break;
            }
            v = frame[save_order(frn, frlen)];
            frn++;
            if (frn == frlen) {
                int i;
                for (i = 0; i < frlen; i++) saved_frame[i] = frame[i];
                saved_len = frlen;
                TRACE("FSAVE: %d byte frame transferred, now idle", frlen);
                save_asked = 0;
                set_state(ST_IDLE);
                response = PRIM_NULL_IDLE;
            }
            break;
        }
        if (state != ST_XFER_OUT) {
            violation("operand CIR read when no transfer-from-FPCP primitive was outstanding");
            v = 0xff;
            break;
        }
        if (opn >= oplen) {
            violation("operand CIR read past the length the primitive asked for");
            v = 0xff;
            break;
        }
        if (off != CIR_OPERAND + (opn & 3)) {
            violation("operand CIR byte read from the wrong port of the four");
            v = 0xff;
            break;
        }
        v = opbuf[opn++];
        if (opn == oplen) operand_transfer_done();
        break;

    case CIR_RESTORE:
    case CIR_RESTORE + 1:
        /* 7.2.4: a valid format word reads back unchanged; an invalid one
         * reads back as the illegal value. */
        v = (off == CIR_RESTORE) ? (rest_fmt >> 8) : (rest_fmt & 0xff);
        if (off == CIR_RESTORE + 1 && state == ST_REST_FMT) {
            if (rest_fmt == FMT_ILLEGAL) {
                set_state(ST_VIOLATION);    /* awaiting an abort, 7.2.4 */
            } else if (rest_fmt == FMT_NULL) {
                int i;
                /* The same as a hardware reset, 10.2 */
                for (i = 0; i < 8; i++) fp[i] = NAN;
                fpcr = fpsr = 0;
                response = PRIM_NULL_IDLE;
                cond_answer_pending = 0;
                in_abort_window = 0;
                state_touched = 0;
                restore_count++;
                set_state(ST_RESET);
            } else {
                frlen = FRAME_IDLE_SIZE;
                frn = 0;
                set_state(ST_REST_XFER);
            }
        }
        break;

    case CIR_SAVE:
    case CIR_SAVE + 1:
        /* 7.2.3: a read suspends anything executing and starts a state save.
         * It is illegal only during a frame transfer, when the invalid
         * format word comes back instead. */
        if (state == ST_SAVE_XFER || state == ST_REST_XFER ||
            state == ST_REST_FMT) {
            v = (off == CIR_SAVE) ? (FMT_ILLEGAL >> 8) : (FMT_ILLEGAL & 0xff);
            if (off == CIR_SAVE)
                TRACE("save CIR read during a frame transfer: illegal, $%04X",
                      FMT_ILLEGAL);
            break;
        }
        if (off == CIR_SAVE) {              /* the high byte decides */
            if (!state_touched) {
                save_fmt = FMT_NULL;
                TRACE("FSAVE: null frame, $%04X: nothing has changed since "
                      "reset or the last null restore", save_fmt);
            } else if (!save_asked) {
                save_fmt = FMT_NOTREADY;
                save_asked = 1;
                notready_count++;
                TRACE("FSAVE: not ready, come again, $%04X", save_fmt);
            } else {
                save_fmt = FMT_IDLE;
                TRACE("FSAVE: idle frame, $%04X, %d bytes of state",
                      save_fmt, FRAME_IDLE_SIZE);
            }
            v = save_fmt >> 8;
        } else {
            v = save_fmt & 0xff;
            /* The low byte read completes the format word, which is where
             * the next expected access is decided. */
            if (save_fmt == FMT_IDLE) {
                int i;
                /* Build the frame and keep the context it stands for. The
                 * first four bytes are its key; the rest is a pattern that
                 * only has to come back unchanged. */
                if (frame_stale || saved_len == 0) {
                    frlen = FRAME_IDLE_SIZE;
                    for (i = 0; i < frlen; i++)
                        frame[i] = (uint8_t)(0xA0 + i + (save_count & 0x0f));
                    frame_stale = 0;
                } else {            /* nothing has run: the same state */
                    frlen = saved_len;
                    for (i = 0; i < frlen; i++) frame[i] = saved_frame[i];
                }
                for (i = 0; i < 4; i++) ctx_key[i] = frame[i];
                for (i = 0; i < 8; i++) ctx_fp[i] = fp[i];
                ctx_fpcr = fpcr; ctx_fpsr = fpsr;
                ctx_valid = 1;
                frn = 0;
                save_count++;
                set_state(ST_SAVE_XFER);
            } else if (save_fmt == FMT_NULL) {
                /* 7.2.3: the FPCP is in the reset state and the next access
                 * is to the command or condition CIR. */
                save_count++;
                save_asked = 0;
                set_state(ST_RESET);
            }
            /* not-ready leaves the state alone: the next expected access is
             * another read of the save CIR. */
        }
        break;

    case CIR_REGSELECT: case CIR_REGSELECT + 1:
        fprintf(stderr, "[68882] FMOVEM register select is not modelled\n");
        unmodelled_count++;
        v = 0xff;
        break;

    /* Write-only registers read as all ones (7.2). */
    case CIR_CONTROL: case CIR_CONTROL + 1:
    case CIR_COMMAND: case CIR_COMMAND + 1:
    case CIR_CONDITION: case CIR_CONDITION + 1:
    case CIR_OPWORD: case CIR_OPWORD + 1:
    case CIR_INSTADDR: case CIR_INSTADDR + 1:
    case CIR_INSTADDR + 2: case CIR_INSTADDR + 3:
    default:
        v = 0xff;
        break;
    }

    TRACE("read  $%02X -> $%02X  (CIR offset $%02X)", port & 0xff, v, off);
    return v;
}

void mc68882_summary(void)
{
    if (c_fpu_base < 0) return;
    fprintf(stderr, "[68882] %lu protocol violation(s), %lu abort(s)",
            viol_count, abort_count);
    if (unmodelled_count)
        fprintf(stderr, ", %lu INSTRUCTION(S) NOT MODELLED, answers are wrong",
                unmodelled_count);
    if (odd_abort_count)
        fprintf(stderr, ", %lu of them outside an abort window", odd_abort_count);
    if (save_count || restore_count)
        fprintf(stderr, ", %lu FSAVE(s) and %lu FRESTORE(s)",
                save_count, restore_count);
    if (notready_count)
        fprintf(stderr, ", %lu not-ready answer(s)", notready_count);
    if (bsun_count)
        fprintf(stderr, ", %lu IEEE-nonaware predicate(s) on an unordered result",
                bsun_count);
    fprintf(stderr, "\n");
}
