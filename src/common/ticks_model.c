/*
 * Listing parse and a static T-state model, shared by z88dk-zcc-multi and 80cc.
 * Times are documented chip values from the mnemonic and operands.
 * The listing byte count is not an input (80cc line numbers are not trusted).
 */

#include "ticks_model.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32) || defined(WIN32)
#ifndef strncasecmp
#define strncasecmp(a, b, n) strnicmp((a), (b), (n))
#endif
#else
#include <strings.h>
#endif

enum {
    OP_EMPTY = 0,
    OP_R8,
    OP_IR,
    OP_RP,
    OP_IX,
    OP_MEM_HL,
    OP_MEM_RP,
    OP_MEM_IX,
    OP_MEM_SP,
    OP_MEM_C,
    OP_MEM_ABS,
    OP_IMM
};

static const char *skip_ws(const char *s)
{
    while (*s == ' ' || *s == '\t' || *s == '\r')
        s++;
    return s;
}

static int hex_digit(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

/* Map a z80asm --cpu= token to a ticks table. Unknown names are Z80.
 */
int ticks_cpu_from_name(const char *cpu)
{
    if (!cpu)
        return TICKS_CPU_Z80;
    if (strcmp(cpu, "8085") == 0)
        return TICKS_CPU_8085;
    if (strcmp(cpu, "8080") == 0)
        return TICKS_CPU_8080;
    if (strcmp(cpu, "vm1") == 0)
        return TICKS_CPU_VM1;
    if (strcmp(cpu, "gbz80") == 0)
        return TICKS_CPU_GBZ80;
    if (strcmp(cpu, "z180") == 0)
        return TICKS_CPU_Z180;
    if (strcmp(cpu, "kc160") == 0)
        return TICKS_CPU_KC160;
    if (strcmp(cpu, "r800") == 0)
        return TICKS_CPU_R800;
    if (strcmp(cpu, "z80n") == 0)
        return TICKS_CPU_Z80N;
    if (strcmp(cpu, "ez80_z80") == 0 || strcmp(cpu, "ez80") == 0)
        return TICKS_CPU_EZ80;
    /* r2ka / r3k share the Rabbit 2000 word ops. r4k and r6k add more. ticks times r5k as r4k, so this does too. */
    if (strncmp(cpu, "r6", 2) == 0)
        return TICKS_CPU_R6K;
    if (strncmp(cpu, "r4", 2) == 0 || strncmp(cpu, "r5", 2) == 0)
        return TICKS_CPU_R4K;
    if (strncmp(cpu, "r2", 2) == 0 || strncmp(cpu, "r3", 2) == 0)
        return TICKS_CPU_R2KA;
    return TICKS_CPU_Z80;
}

/* Listing opcode byte count, and the source text after the hex dump.
 * Line numbers are ignored (80cc can put the wrong source line on an opcode). */
int listing_parse_line(const char *line, char *src, size_t src_sz)
{
    const char *p = line;
    int nhex = 0;
    int digits = 0;

    src[0] = 0;

    while (*p == ' ')
        p++;
    if (isdigit((unsigned char)*p)) {
        while (isdigit((unsigned char)*p))
            p++;
    }
    while (*p == ' ')
        p++;

    if (hex_digit(p[0]) >= 0 && hex_digit(p[1]) >= 0 &&
        hex_digit(p[2]) >= 0 && hex_digit(p[3]) >= 0 &&
        (p[4] == ' ' || p[4] == '\t')) {
        p += 4;
        while (*p == ' ')
            p++;
        while (hex_digit(p[0]) >= 0 && hex_digit(p[1]) >= 0) {
            nhex++;
            p += 2;
            digits += 2;
            if (digits >= 16)
                break;
        }
        while (*p == ' ')
            p++;
    }

    snprintf(src, src_sz, "%s", skip_ws(p));

    if (nhex == 0) {
        int i = 0;
        while (line[i] == ' ')
            i++;
        if (i >= 12 && hex_digit(line[i]) >= 0) {
            p = line + i;
            while (hex_digit(p[0]) >= 0 && hex_digit(p[1]) >= 0) {
                nhex++;
                p += 2;
            }
        }
    }
    return nhex;
}

static int is_cc_token(const char *s, size_t n)
{
    static const char *cc[] = {
        "z", "nz", "c", "nc", "po", "pe", "p", "m", "k", "nk", "v", "of", NULL
    };
    int i;
    char buf[8];

    if (n == 0 || n >= sizeof(buf))
        return 0;
    for (i = 0; i < (int)n; i++)
        buf[i] = (char)tolower((unsigned char)s[i]);
    buf[n] = 0;
    for (i = 0; cc[i]; i++) {
        if (strcmp(buf, cc[i]) == 0)
            return 1;
    }
    return 0;
}

static const char *read_ident_n(const char *p, char *out, size_t outsz, int lower)
{
    size_t n = 0;

    p = skip_ws(p);
    while (*p && (isalnum((unsigned char)*p) || *p == '_' || *p == '\'')) {
        if (n + 1 < outsz) {
            char c = *p;
            if (lower)
                c = (char)tolower((unsigned char)c);
            out[n++] = c;
        }
        p++;
    }
    out[n] = 0;
    return p;
}

static const char *read_ident(const char *p, char *out, size_t outsz)
{
    return read_ident_n(p, out, outsz, 1);
}

static int parse_imm(const char *s, long *val)
{
    char *end = NULL;
    const char *p = skip_ws(s);
    int hex = 0;
    long v;

    if (*p == 0)
        return 0;
    if (*p == '$') {
        hex = 1;
        p++;
    } else if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        hex = 1;
        p += 2;
    }
    v = strtol(p, &end, hex ? 16 : 10);
    if (end == p)
        return 0;
    if (!hex && (*end == 'h' || *end == 'H'))
        v = strtol(p, &end, 16);
    if (end == p)
        return 0;
    *val = v;
    return 1;
}

static const char *mnem_and_rest(const char *src, char *mnem, size_t n)
{
    return skip_ws(read_ident(src, mnem, n));
}

/* jp/jr/djnz/call/ret. *indirect is 1 for jp (hl)/(ix)/(iy).
 * *cond is 1 when a condition code is present. Buffers may be NULL. */
int parse_control(const char *src, int *kind, int *cond, int *indirect,
                  char *target, size_t target_sz, char *cc, size_t cc_sz)
{
    char mnem[16];
    const char *p;
    char tok[64];
    int lk = CTL_NONE;

    if (kind)
        *kind = CTL_NONE;
    if (cond)
        *cond = 0;
    if (indirect)
        *indirect = 0;
    if (target && target_sz)
        target[0] = 0;
    if (cc && cc_sz)
        cc[0] = 0;

    p = mnem_and_rest(src, mnem, sizeof(mnem));
    if (strcmp(mnem, "jp") == 0) {
        if (kind)
            *kind = CTL_JP;
        lk = CTL_JP;
    } else if (strcmp(mnem, "jr") == 0) {
        if (kind)
            *kind = CTL_JR;
        lk = CTL_JR;
    } else if (strcmp(mnem, "djnz") == 0) {
        if (kind)
            *kind = CTL_DJNZ;
        lk = CTL_DJNZ;
    } else if (strcmp(mnem, "call") == 0) {
        if (kind)
            *kind = CTL_CALL;
        lk = CTL_CALL;
    } else if (strcmp(mnem, "ret") == 0 || strcmp(mnem, "reti") == 0 ||
               strcmp(mnem, "retn") == 0) {
        if (kind)
            *kind = CTL_RET;
        lk = CTL_RET;
    } else {
        return 0;
    }

    p = skip_ws(p);
    if (*p == '(') {
        if (indirect)
            *indirect = 1;
        return 1;
    }
    if (*p == '.')
        p++;

    p = read_ident_n(p, tok, sizeof(tok), 1);
    p = skip_ws(p);
    if (*p == ',' && is_cc_token(tok, strlen(tok))) {
        if (cond)
            *cond = 1;
        if (cc && cc_sz)
            snprintf(cc, cc_sz, "%s", tok);
        p = skip_ws(p + 1);
        if (*p == '.')
            p++;
        read_ident_n(p, tok, sizeof(tok), 0);
        if (target && target_sz)
            snprintf(target, target_sz, "%s", tok);
        return 1;
    }
    if (lk == CTL_RET) {
        if (tok[0] && is_cc_token(tok, strlen(tok))) {
            if (cond)
                *cond = 1;
            if (cc && cc_sz)
                snprintf(cc, cc_sz, "%s", tok);
        }
        return 1;
    }
    if (target && target_sz && tok[0]) {
        /* Unconditional jp/jr/call/djnz: keep the source spelling of the label. */
        const char *t = skip_ws(mnem_and_rest(src, mnem, sizeof(mnem)));
        if (*t == '.')
            t++;
        read_ident_n(t, tok, sizeof(tok), 0);
        snprintf(target, target_sz, "%s", tok);
    }
    return 1;
}

int parse_ld_imm(const char *src, char *reg, size_t reg_sz, long *val)
{
    char mnem[16];
    const char *p;
    char r[16];

    p = mnem_and_rest(src, mnem, sizeof(mnem));
    if (strcmp(mnem, "ld") != 0)
        return 0;
    p = skip_ws(read_ident(p, r, sizeof(r)));
    if (*p != ',')
        return 0;
    p = skip_ws(p + 1);
    if (*p == '(' || isalpha((unsigned char)*p) || *p == '_')
        return 0;
    if (!parse_imm(p, val))
        return 0;
    if (reg && reg_sz)
        snprintf(reg, reg_sz, "%s", r);
    return 1;
}

int parse_reg_op(const char *src, const char *op, char *reg, size_t reg_sz)
{
    char mnem[16];
    const char *p;
    char r[16];

    p = mnem_and_rest(src, mnem, sizeof(mnem));
    if (strcmp(mnem, op) != 0)
        return 0;
    read_ident(p, r, sizeof(r));
    if (!r[0])
        return 0;
    if (reg && reg_sz)
        snprintf(reg, reg_sz, "%s", r);
    return 1;
}

int parse_or_reg(const char *src, char *reg, size_t reg_sz)
{
    char mnem[16];
    const char *p;
    char r[16];

    p = mnem_and_rest(src, mnem, sizeof(mnem));
    if (strcmp(mnem, "or") != 0)
        return 0;
    p = skip_ws(p);
    if (p[0] == 'a' && p[1] == ',')
        p = skip_ws(p + 2);
    read_ident(p, r, sizeof(r));
    if (!r[0])
        return 0;
    if (reg && reg_sz)
        snprintf(reg, reg_sz, "%s", r);
    return 1;
}

static int pick(int taken, int t_yes, int t_no)
{
    return taken ? t_yes : t_no;
}

/* One comma-separated operand, lowercased. Nested () stay in the token. */
static const char *copy_op(const char *p, char *out, size_t n)
{
    size_t i = 0;
    int depth = 0;

    p = skip_ws(p);
    while (*p && *p != ';' && *p != '\n' && !(depth == 0 && *p == ',')) {
        if (*p == '(')
            depth++;
        else if (*p == ')')
            depth--;
        if (i + 1 < n)
            out[i++] = (char)tolower((unsigned char)*p);
        p++;
    }
    while (i && (out[i - 1] == ' ' || out[i - 1] == '\t'))
        i--;
    out[i] = 0;
    if (*p == ',')
        p++;
    return skip_ws(p);
}

static int ident_eq(const char *s, const char *tok)
{
    size_t n = strlen(tok);

    s = skip_ws(s);
    if (strncasecmp(s, tok, n) != 0)
        return 0;
    return s[n] == 0 || !(isalnum((unsigned char)s[n]) || s[n] == '_');
}

/* Operand kind. *ix is 1 for ix/iy, (ix+d)/(iy+d), and index halves.
 * IY uses the same OP_IX / OP_MEM_IX tags as IX. */
static int classify(const char *tok, int *ix)
{
    char inner[32];
    const char *p;

    if (ix)
        *ix = 0;
    tok = skip_ws(tok);
    if (!tok[0] || tok[0] == ';')
        return OP_EMPTY;
    if (tok[0] == '(') {
        p = skip_ws(tok + 1);
        p = read_ident(p, inner, sizeof(inner));
        if (ident_eq(inner, "ix") || ident_eq(inner, "iy")) {
            if (ix)
                *ix = 1;
            return OP_MEM_IX;
        }
        /* ident_eq so VM1 (hl') is (hl) plus the RS prefix. */
        if (ident_eq(inner, "hl"))
            return OP_MEM_HL;
        if (ident_eq(inner, "bc") || ident_eq(inner, "de"))
            return OP_MEM_RP;
        if (ident_eq(inner, "sp"))
            return OP_MEM_SP;
        if (ident_eq(inner, "c"))
            return OP_MEM_C;
        return OP_MEM_ABS;
    }
    if (ident_eq(tok, "ix") || ident_eq(tok, "iy")) {
        if (ix)
            *ix = 1;
        return OP_IX;
    }
    if (ident_eq(tok, "ixh") || ident_eq(tok, "ixl") ||
        ident_eq(tok, "iyh") || ident_eq(tok, "iyl")) {
        if (ix)
            *ix = 1;
        return OP_R8;
    }
    if (ident_eq(tok, "a") || ident_eq(tok, "b") || ident_eq(tok, "c") ||
        ident_eq(tok, "d") || ident_eq(tok, "e") || ident_eq(tok, "h") ||
        ident_eq(tok, "l") || ident_eq(tok, "f"))
        return OP_R8;
    if (ident_eq(tok, "i") || ident_eq(tok, "r"))
        return OP_IR;
    if (ident_eq(tok, "bc") || ident_eq(tok, "de") || ident_eq(tok, "hl") ||
        ident_eq(tok, "sp") || ident_eq(tok, "af"))
        return OP_RP;
    return OP_IMM;
}

static int rp_is_hl(const char *tok)
{
    return ident_eq(tok, "hl");
}

static int is_idx(const char *tok)
{
    return ident_eq(tok, "ix") || ident_eq(tok, "iy");
}

static int is_bd(const char *tok)
{
    return ident_eq(tok, "bc") || ident_eq(tok, "de");
}

static int rp_copy_ok(const char *a, const char *b)
{
    /* z80asm synthetic: ld among bc/de/hl only. Two 8-bit loads. */
    return (ident_eq(a, "bc") || ident_eq(a, "de") || ident_eq(a, "hl")) &&
           (ident_eq(b, "bc") || ident_eq(b, "de") || ident_eq(b, "hl"));
}

static int cpu_is_rabbit(int cpu)
{
    return cpu == TICKS_CPU_R2KA || cpu == TICKS_CPU_R4K || cpu == TICKS_CPU_R6K;
}

/* z80asm expansion of `ex`. Native 4 T on Z80-family / 808x; gbz80 has
 * no native swap (`push hl` / `push de` / `pop hl` / `pop de` = 56).
 * `ex (sp),hl` is native on Z80-family / 808x and a helper on gbz80. */
static int ticks_ex(int cpu, const char *rest)
{
    char a[64], b[64];
    int ka, ixa = 0, ixb = 0;
    const char *p;

    p = copy_op(rest, a, sizeof(a));
    copy_op(p, b, sizeof(b));
    ka = classify(a, &ixa);
    classify(b, &ixb);
    if (cpu == TICKS_CPU_GBZ80) {
        if (ka == OP_MEM_SP)
            return 148;
        if ((ident_eq(a, "de") && ident_eq(b, "hl")) ||
            (ident_eq(a, "hl") && ident_eq(b, "de")))
            return 56;
        return -1;
    }
    if (cpu == TICKS_CPU_8080 || cpu == TICKS_CPU_VM1)
        return (ka == OP_MEM_SP) ? 18 : 4;
    if (cpu == TICKS_CPU_8085)
        return (ka == OP_MEM_SP) ? 16 : 4;
    if (ka == OP_MEM_SP)
        return (ixa || ixb) ? 23 : 19;
    return 4;
}

/* ldi / ldir family: one-trip stand-in. apply_block_repeats overwrites
 * the repeating forms with 21 × BC. */
static int ticks_xfer_once(const char *mnem)
{
    return strcmp(mnem, "ldi") == 0 || strcmp(mnem, "ldd") == 0 ||
           strcmp(mnem, "cpi") == 0 || strcmp(mnem, "cpd") == 0 ||
           strcmp(mnem, "ldir") == 0 || strcmp(mnem, "lddr") == 0 ||
           strcmp(mnem, "cpir") == 0 || strcmp(mnem, "cpdr") == 0;
}

/* Two 8-bit ld r,r. Never a native 16-bit op on these chips. */
static int ticks_rp_copy(int cpu)
{
    if (cpu == TICKS_CPU_8080 || cpu == TICKS_CPU_VM1)
        return 10;
    if (cpu_is_rabbit(cpu))
        return 4;
    return 8;
}

/*
 * Pair rotate/shift: native T-states, else two CB ops, else -1 (helper call).
 * 80cc emits the mnemonic; z80asm expands it per CPU.
 */
static int ticks_rp_shift(int cpu, const char *mnem, const char *rp)
{
    if (!rp || !rp[0])
        return -1;
    if (cpu == TICKS_CPU_8080 || cpu == TICKS_CPU_VM1)
        return -1;
    if (cpu == TICKS_CPU_8085) {
        if (strcmp(mnem, "rl") == 0 && ident_eq(rp, "de"))
            return 10;
        if (strcmp(mnem, "sra") == 0 && ident_eq(rp, "hl"))
            return 7;
        return -1;
    }
    if (cpu_is_rabbit(cpu)) {
        if (strcmp(mnem, "rl") == 0 && ident_eq(rp, "de"))
            return 2;
        if (strcmp(mnem, "rr") == 0 && (ident_eq(rp, "de") || ident_eq(rp, "hl")))
            return 2;
        if (cpu == TICKS_CPU_R4K || cpu == TICKS_CPU_R6K) {
            if (strcmp(mnem, "rl") == 0 &&
                (ident_eq(rp, "bc") || ident_eq(rp, "hl")))
                return 2;
            if (strcmp(mnem, "rr") == 0 && ident_eq(rp, "bc"))
                return 2;
            if (strcmp(mnem, "rlc") == 0 &&
                (ident_eq(rp, "bc") || ident_eq(rp, "de")))
                return 2;
            if (strcmp(mnem, "rrc") == 0 &&
                (ident_eq(rp, "bc") || ident_eq(rp, "de")))
                return 2;
        }
        return 8; /* two CB register ops at 4 T each */
    }
    return 16; /* two CB register ops at 8 T each (z80 / z180 / z80n / gbz80) */
}

/*
 * ld involving ix/iy as a whole register. Same rule as other synthetics:
 * native time, else the z80asm expansion sum. IY matches IX.
 *
 * Rabbit ld hl,ix/iy and ld ix/iy,hl are native (FD/DD 7C / 7D) = 4 T.
 * Z80/Z80N ld iy,bc is two prefixed 8-bit loads = 16 T. Z180 has no
 * index halves, so push rp / pop iy = 25 T. ld iy,hl is push hl / pop iy
 * = 25 T. ld ix,iy is push / pop of two index regs = 29 T.
 */
static int ticks_idx_copy(int cpu, const char *a, const char *b)
{
    int a_idx = is_idx(a);
    int b_idx = is_idx(b);
    int a_hl = rp_is_hl(a);
    int b_hl = rp_is_hl(b);
    int a_bd = is_bd(a);
    int b_bd = is_bd(b);

    if (!(a_idx || b_idx))
        return -1;
    if (!(a_idx || a_hl || a_bd) || !(b_idx || b_hl || b_bd))
        return -1;
    if (cpu_is_rabbit(cpu) && ((a_hl && b_idx) || (a_idx && b_hl)))
        return 4;
    if (a_idx && b_idx)
        return 29;
    if ((a_idx && b_hl) || (a_hl && b_idx))
        return 25;
    if ((a_idx && b_bd) || (a_bd && b_idx)) {
        if (cpu == TICKS_CPU_Z80 || cpu == TICKS_CPU_Z80N)
            return 16;
        return 25;
    }
    return -1;
}

/* Word load/store mnemonics. Native when the chip has them, else two byte ops. */
static int ticks_ld_word(int cpu, int ka, int kb, const char *a, const char *b)
{
    int hl_a = ka == OP_RP && rp_is_hl(a);
    int hl_b = kb == OP_RP && rp_is_hl(b);

    /* bc/de/hl through (ix+d)/(iy+d). ix/iy as the word is not this op. */
    if (ka == OP_RP && kb == OP_MEM_IX) {
        if (cpu_is_rabbit(cpu) && hl_a)
            return 11;
        return 38; /* ld r,(ix+d) twice at 19 T */
    }
    if (ka == OP_MEM_IX && kb == OP_RP) {
        if (cpu_is_rabbit(cpu) && hl_b)
            return 11;
        return 38;
    }
    if (ka == OP_RP && kb == OP_MEM_HL)
        return (cpu == TICKS_CPU_GBZ80) ? 32 : 26;
    if (ka == OP_MEM_HL && kb == OP_RP)
        return (cpu == TICKS_CPU_GBZ80) ? 32 : 26;
    /* ld iy,(hl) / ld (hl),iy: push/pop + two (hl) byte ops. */
    if ((ka == OP_IX && kb == OP_MEM_HL) || (ka == OP_MEM_HL && kb == OP_IX))
        return 72;
    if (hl_a && kb == OP_MEM_RP)
        return 34; /* z80asm: ex de,hl / two (hl) / ex */
    if (ka == OP_MEM_RP && hl_b)
        return 34;
    if (cpu_is_rabbit(cpu)) {
        if (hl_a && kb == OP_MEM_SP)
            return 9;
        if (ka == OP_MEM_SP && hl_b)
            return 9;
    }
    return -1;
}

/* "sp+4" / "hl + 0" — 8085 ld de,sp+* / ld de,hl+*. Offset is unsigned. */
static int plus_off_base(const char *tok, const char *rp)
{
    const char *p = skip_ws(tok);
    size_t n = strlen(rp);

    if (strncasecmp(p, rp, n) != 0)
        return 0;
    p += n;
    if (isalnum((unsigned char)*p) || *p == '_')
        return 0;
    p = skip_ws(p);
    return *p == '+';
}

static int mem_rp_is(const char *tok, const char *rp)
{
    const char *p = skip_ws(tok);

    if (*p != '(')
        return 0;
    p = skip_ws(p + 1);
    return ident_eq(p, rp);
}

/* Native and synthetic ld on Z80-family / Rabbit. Return -1 if unknown. */
static int ticks_z80_ld_base(int cpu, const char *a, const char *b, int ka, int kb,
                             int ixa, int ixb)
{
    if (ka == OP_R8 && kb == OP_R8)
        return (ixa || ixb) ? 8 : 4;
    if (ka == OP_R8 && kb == OP_IMM)
        return ixa ? 11 : 7;
    if (ka == OP_R8 && kb == OP_MEM_HL)
        return 7;
    if (ka == OP_R8 && kb == OP_MEM_IX)
        return 19;
    if (ka == OP_R8 && kb == OP_MEM_RP)
        return 7;
    if (ka == OP_R8 && kb == OP_MEM_ABS)
        return 13;
    if (ka == OP_R8 && kb == OP_IR)
        return 9;
    if (ka == OP_MEM_HL && kb == OP_R8)
        return 7;
    if (ka == OP_MEM_HL && kb == OP_IMM)
        return 10;
    if (ka == OP_MEM_IX && (kb == OP_R8 || kb == OP_IMM))
        return 19;
    if (ka == OP_MEM_RP && kb == OP_R8)
        return 7;
    if (ka == OP_MEM_ABS && kb == OP_R8)
        return 13;
    if (ka == OP_MEM_ABS && (kb == OP_RP || kb == OP_IX))
        return (kb == OP_RP && rp_is_hl(b)) ? 16 : 20;
    if ((ka == OP_RP || ka == OP_IX) && kb == OP_IMM)
        return (ka == OP_IX) ? 14 : 10;
    if ((ka == OP_RP || ka == OP_IX) && kb == OP_MEM_ABS)
        return (ka == OP_RP && rp_is_hl(a)) ? 16 : 20;
    if (ka == OP_RP && kb == OP_RP && rp_copy_ok(a, b))
        return ticks_rp_copy(cpu);
    if (ka == OP_RP && ident_eq(a, "sp") && kb == OP_RP && rp_is_hl(b))
        return 6;
    if (ka == OP_RP && ident_eq(a, "sp") && kb == OP_IX)
        return 10;
    if (ka == OP_IX && ident_eq(b, "sp") && kb == OP_RP)
        return 10;
    if (ka == OP_IR && kb == OP_R8)
        return 9;
    if (ka == OP_IX || kb == OP_IX) {
        int idx = ticks_idx_copy(cpu, a, b);
        if (idx >= 0)
            return idx;
    }

    /* Word via (ix+d) / (iy+d) / (hl) / (de) / (sp+n). */
    {
        int t = ticks_ld_word(cpu, ka, kb, a, b);
        if (t >= 0)
            return t;
    }
    return -1;
}

/* `(hl+)` / `(hl-)` are z80asm synthetics of the access plus inc/dec hl. */
static int hl_postop(const char *t)
{
    t = skip_ws(t);
    return t[0] == '(' && ident_eq(skip_ws(t + 1), "hl") &&
           (strchr(t, '+') || strchr(t, '-')) && strchr(t, ')') &&
           strpbrk(t, "+-") < strchr(t, ')');
}

static int ticks_z80_ld(int cpu, const char *a, const char *b, int ka, int kb,
                        int ixa, int ixb)
{
    int t = ticks_z80_ld_base(cpu, a, b, ka, kb, ixa, ixb);

    if (ka == OP_MEM_HL && hl_postop(a))
        t += 6;
    if (kb == OP_MEM_HL && hl_postop(b))
        t += 6;
    return t;
}

/* inc/dec. *ix selects the prefixed 8-bit time (ixh / (ix+d) already classified). */
static int ticks_z80_incdec(int k, int ix)
{
    if (k == OP_MEM_IX)
        return 23;
    if (k == OP_IX)
        return 10;
    if (k == OP_MEM_HL)
        return 11;
    if (k == OP_RP)
        return 6;
    if (k == OP_R8)
        return ix ? 8 : 4;
    return -1;
}

/* 8-bit ALU operand time. *ix is the prefixed (ix+d)/ixh extra. */
static int ticks_z80_alu8(int k, int ix)
{
    if (k == OP_MEM_IX)
        return 19;
    if (k == OP_MEM_HL)
        return 7;
    if (k == OP_IMM)
        return ix ? 11 : 7;
    if (k == OP_R8)
        return ix ? 8 : 4;
    return -1;
}

static int is_alu8(const char *m)
{
    return strcmp(m, "and") == 0 || strcmp(m, "or") == 0 ||
           strcmp(m, "xor") == 0 || strcmp(m, "sub") == 0 ||
           strcmp(m, "cp") == 0 || strcmp(m, "add") == 0 ||
           strcmp(m, "adc") == 0 || strcmp(m, "sbc") == 0;
}

static int is_shift8(const char *m)
{
    return strcmp(m, "rl") == 0 || strcmp(m, "rr") == 0 ||
           strcmp(m, "rlc") == 0 || strcmp(m, "rrc") == 0 ||
           strcmp(m, "sla") == 0 || strcmp(m, "sra") == 0 ||
           strcmp(m, "srl") == 0 || strcmp(m, "sll") == 0;
}

static int set_fb(int *fallback, int t)
{
    if (fallback)
        *fallback = 1;
    return t;
}

/* Z180 extras. Zilog names. Documented T-states. slp is halt-like. */
static int ticks_z180_ext(const char *mnem, const char *rest, int *fallback)
{
    char a[64];
    int ka;

    if (strcmp(mnem, "mlt") == 0)
        return 17;
    if (strcmp(mnem, "in0") == 0)
        return 12;
    if (strcmp(mnem, "out0") == 0)
        return 13;
    if (strcmp(mnem, "tstio") == 0)
        return 12;
    if (strcmp(mnem, "slp") == 0)
        return set_fb(fallback, 8);
    if (strcmp(mnem, "otim") == 0 || strcmp(mnem, "otdm") == 0)
        return 14;
    if (strcmp(mnem, "otimr") == 0 || strcmp(mnem, "otdmr") == 0)
        return 16;
    if (strcmp(mnem, "tst") == 0) {
        copy_op(rest, a, sizeof(a));
        ka = classify(a, NULL);
        if (ka == OP_R8)
            return 7;
        if (ka == OP_IMM)
            return 9;
        if (ka == OP_MEM_HL)
            return 10;
    }
    return -1;
}

static int rp_adda(const char *tok)
{
    return ident_eq(tok, "hl") || ident_eq(tok, "de") || ident_eq(tok, "bc");
}

/* Z80N extras. Zilog names. Times from the Next extended-ISA list. */
/* Next extras. Zilog names. Times from the Next extended-ISA list. */
static int ticks_z80n_ext(const char *mnem, const char *rest)
{
    char a[64], b[64];
    int ka, kb;
    const char *p;

    if (strcmp(mnem, "mul") == 0)
        return 8;
    if (strcmp(mnem, "swapnib") == 0 || strcmp(mnem, "mirror") == 0)
        return 8;
    if (strcmp(mnem, "test") == 0 || strcmp(mnem, "tst") == 0)
        return 11;
    if (strcmp(mnem, "bsla") == 0 || strcmp(mnem, "bsra") == 0 ||
        strcmp(mnem, "bsrl") == 0 || strcmp(mnem, "bsrf") == 0 ||
        strcmp(mnem, "brlc") == 0)
        return 8;
    if (strcmp(mnem, "outinb") == 0)
        return 16;
    if (strcmp(mnem, "pixelad") == 0 || strcmp(mnem, "pixeldn") == 0 ||
        strcmp(mnem, "setae") == 0)
        return 8;
    if (strcmp(mnem, "ldix") == 0 || strcmp(mnem, "lddx") == 0)
        return 16;
    if (strcmp(mnem, "ldirx") == 0 || strcmp(mnem, "lddrx") == 0 ||
        strcmp(mnem, "ldpirx") == 0)
        return 16;
    if (strcmp(mnem, "ldws") == 0)
        return 14;

    p = copy_op(rest, a, sizeof(a));
    copy_op(p, b, sizeof(b));
    ka = classify(a, NULL);
    kb = classify(b, NULL);

    if (strcmp(mnem, "nextreg") == 0)
        return (kb == OP_R8) ? 17 : 20;
    if (strcmp(mnem, "push") == 0 && ka == OP_IMM)
        return 23;
    if (strcmp(mnem, "add") == 0 && rp_adda(a)) {
        if (kb == OP_R8 && ident_eq(b, "a"))
            return 8;
        if (kb == OP_IMM)
            return 16;
    }
    return -1;
}

/* eZ80 in Z80 mode: cycles from the eZ80 CPU User Manual (UM0077) instruction pages, ADL = 0.
   Returns -1 for an instruction this table does not cover. */
static int ez80_time(const char *mnem, const char *rest, int cond, int taken)
{
    char a[64], b[64];
    const char *p = copy_op(rest, a, sizeof(a));
    int ka, kb, ixa = 0, ixb = 0;

    copy_op(p, b, sizeof(b));
    ka = classify(a, &ixa);
    kb = classify(b, &ixb);

    if (!strcmp(mnem, "nop") || !strcmp(mnem, "scf") || !strcmp(mnem, "ccf") ||
        !strcmp(mnem, "cpl") || !strcmp(mnem, "rlca") || !strcmp(mnem, "rrca") ||
        !strcmp(mnem, "rla") || !strcmp(mnem, "rra") || !strcmp(mnem, "exx") ||
        !strcmp(mnem, "di") || !strcmp(mnem, "ei") || !strcmp(mnem, "daa"))
        return 1;
    if (!strcmp(mnem, "neg") || !strcmp(mnem, "im"))
        return 2;
    if (!strcmp(mnem, "jp") && !cond)
        return ka == OP_MEM_HL ? 3 : (ixa ? 4 : 4);
    if (!strcmp(mnem, "jp"))
        return taken ? 4 : 3;
    if (!strcmp(mnem, "jr"))
        return (!cond || taken) ? 3 : 2;
    if (!strcmp(mnem, "djnz"))
        return taken ? 4 : 2;
    if (!strcmp(mnem, "call"))
        return !cond ? 5 : (taken ? 6 : 3);
    if (!strcmp(mnem, "ret"))
        return !cond ? 5 : (taken ? 6 : 2);
    if (!strcmp(mnem, "reti") || !strcmp(mnem, "retn"))
        return 6;
    if (!strcmp(mnem, "ex")) {
        if (ka == OP_MEM_SP)
            return ixb ? 6 : 5;
        return 1;
    }
    if (!strcmp(mnem, "push") || !strcmp(mnem, "pop"))
        return ixa ? 4 : 3;
    if (!strcmp(mnem, "lea"))
        return 3;
    if (!strcmp(mnem, "pea"))
        return 5;
    if (!strcmp(mnem, "inc") || !strcmp(mnem, "dec")) {
        if (ka == OP_MEM_HL) return 4;
        if (ka == OP_MEM_IX) return 6;
        if (ka == OP_IX) return 2;
        if (ka == OP_R8) return ixa ? 2 : 1;
        return 1;
    }
    if (!strcmp(mnem, "add") || !strcmp(mnem, "adc") || !strcmp(mnem, "sbc")) {
        if (ka == OP_IX) return 2;
        if (ka == OP_RP) return !strcmp(mnem, "add") ? 1 : 2;
    }
    if (is_alu8(mnem)) {
        int k = (kb != OP_EMPTY) ? kb : ka, ix = (kb != OP_EMPTY) ? ixb : ixa;
        if (k == OP_MEM_IX) return 4;
        if (k == OP_MEM_HL) return 2;
        if (k == OP_IMM) return 2;
        return ix ? 2 : 1;
    }
    if (!strcmp(mnem, "bit") || !strcmp(mnem, "res") || !strcmp(mnem, "set")) {
        if (kb == OP_MEM_IX) return 5;
        return kb == OP_MEM_HL ? 3 : 2;
    }
    if (is_shift8(mnem) && ka != OP_RP) {
        if (ka == OP_MEM_IX) return 7;
        return ka == OP_MEM_HL ? 5 : 2;
    }
    if (!strcmp(mnem, "ldi") || !strcmp(mnem, "ldd") || !strcmp(mnem, "ini") ||
        !strcmp(mnem, "ind") || !strcmp(mnem, "outi") || !strcmp(mnem, "outd") ||
        !strcmp(mnem, "rld") || !strcmp(mnem, "rrd"))
        return 5;
    if (!strcmp(mnem, "cpi") || !strcmp(mnem, "cpd"))
        return 3;
    if (!strcmp(mnem, "in") || !strcmp(mnem, "out"))
        return 3;
    if (!strcmp(mnem, "in0") || !strcmp(mnem, "out0") || !strcmp(mnem, "tstio"))
        return 4;
    if (!strcmp(mnem, "mlt"))
        return 6;
    if (!strcmp(mnem, "tst"))
        return ka == OP_R8 ? 2 : 3;
    if (!strcmp(mnem, "ld")) {
        int post = (ka == OP_MEM_HL && hl_postop(a)) || (kb == OP_MEM_HL && hl_postop(b));
        int t = -1;

        if (ka == OP_R8 && kb == OP_R8) t = (ixa || ixb) ? 2 : 1;
        else if (ka == OP_R8 && kb == OP_IMM) t = 2;
        else if (ka == OP_R8 && kb == OP_MEM_HL) t = 2;
        else if (ka == OP_MEM_HL && kb == OP_R8) t = 2;
        else if (ka == OP_MEM_HL && kb == OP_IMM) t = 3;
        else if (ka == OP_R8 && kb == OP_MEM_IX) t = 4;
        else if (ka == OP_MEM_IX && kb == OP_R8) t = 4;
        else if (ka == OP_MEM_IX && kb == OP_IMM) t = 5;
        else if (ka == OP_R8 && kb == OP_MEM_RP) t = 2;
        else if (ka == OP_MEM_RP && kb == OP_R8) t = 2;
        else if (ka == OP_R8 && kb == OP_MEM_ABS) t = 4;
        else if (ka == OP_MEM_ABS && kb == OP_R8) t = 4;
        else if ((ka == OP_R8 && kb == OP_IR) || (ka == OP_IR && kb == OP_R8)) t = 2;
        else if (ka == OP_RP && kb == OP_IMM) t = 3;
        else if (ka == OP_IX && kb == OP_IMM) t = 4;
        else if (ka == OP_RP && kb == OP_MEM_ABS)
            t = (ident_eq(a, "hl") || ident_eq(a, "sp")) ? 5 : 6;
        else if (ka == OP_IX && kb == OP_MEM_ABS) t = 6;
        else if (ka == OP_MEM_ABS && kb == OP_RP) t = ident_eq(b, "hl") ? 5 : 6;
        else if (ka == OP_MEM_ABS && kb == OP_IX) t = 6;
        else if (ident_eq(a, "sp") && ident_eq(b, "hl")) t = 1;
        else if (ident_eq(a, "sp") && kb == OP_IX) t = 2;
        /* a pair to or from IX/IY: two loads of the index halves, or push and pop through HL/IX */
        else if (ka == OP_IX && kb == OP_IX) t = 8;
        else if (((ka == OP_IX && kb == OP_RP && !ident_eq(b, "sp")) ||
                  (ka == OP_RP && kb == OP_IX && !ident_eq(a, "sp"))))
            t = (ident_eq(a, "hl") || ident_eq(b, "hl")) ? 7 : 4;
        /* a register pair copy is two byte moves */
        else if (ka == OP_RP && kb == OP_RP && !ident_eq(a, "sp") && !ident_eq(b, "sp")) t = 2;
        /* native word access through (hl) and (ix+d) */
        else if ((ka == OP_RP || ka == OP_IX) && kb == OP_MEM_HL) t = 4;
        else if (ka == OP_MEM_HL && (kb == OP_RP || kb == OP_IX)) t = 4;
        else if ((ka == OP_RP || ka == OP_IX) && kb == OP_MEM_IX) t = 5;
        else if (ka == OP_MEM_IX && (kb == OP_RP || kb == OP_IX)) t = 5;
        return (t >= 0 && post) ? t + 1 : t;
    }
    return -1;
}

/* KC160 (Kawasaki) with unprefixed (near) addressing: clocks from the KC160 CPU core
   instruction table, Appendix A of the KC160 instruction set manual. The table gives two
   counts per instruction, for odd and even; this uses the first (the emulator does the same).
   Returns -1 for an instruction this table does not cover. */
static int kc160_time(const char *mnem, const char *rest, int cond, int taken)
{
    char a[64], b[64];
    const char *p = copy_op(rest, a, sizeof(a));
    int ka, kb, ixa = 0, ixb = 0;

    copy_op(p, b, sizeof(b));
    ka = classify(a, &ixa);
    kb = classify(b, &ixb);

    if (!strcmp(mnem, "nop") || !strcmp(mnem, "scf") || !strcmp(mnem, "ccf") ||
        !strcmp(mnem, "cpl") || !strcmp(mnem, "rlca") || !strcmp(mnem, "rrca") ||
        !strcmp(mnem, "rla") || !strcmp(mnem, "rra") || !strcmp(mnem, "exx") ||
        !strcmp(mnem, "di") || !strcmp(mnem, "ei") || !strcmp(mnem, "daa"))
        return 1;
    if (!strcmp(mnem, "neg") || !strcmp(mnem, "im"))
        return 2;
    if (!strcmp(mnem, "jp") && !cond) {
        if (ka == OP_MEM_HL) return 2;
        return 3;
    }
    if (!strcmp(mnem, "jp"))
        return taken ? 3 : 2;
    if (!strcmp(mnem, "jr"))
        return (!cond || taken) ? 3 : 2;
    if (!strcmp(mnem, "djnz"))
        return taken ? 4 : 3;
    if (!strcmp(mnem, "call"))
        return !cond ? 5 : (taken ? 6 : 3);
    if (!strcmp(mnem, "ret"))
        return !cond ? 4 : (taken ? 5 : 2);
    if (!strcmp(mnem, "reti"))
        return 8;
    if (!strcmp(mnem, "retn"))
        return 5;
    if (!strcmp(mnem, "rst"))
        return 7;
    if (!strcmp(mnem, "ex")) {
        if (ka == OP_MEM_SP)
            return ixb ? 6 : 5;
        return 1;
    }
    if (!strcmp(mnem, "push"))
        return ixa ? 4 : 3;
    if (!strcmp(mnem, "pop"))
        return ixa ? 4 : 2;
    if (!strcmp(mnem, "inc") || !strcmp(mnem, "dec")) {
        if (ka == OP_MEM_HL) return 5;
        if (ka == OP_MEM_IX) return 7;
        if (ka == OP_IX) return 2;
        if (ka == OP_R8) return ixa ? 2 : 1;
        return 1;
    }
    if (!strcmp(mnem, "add") || !strcmp(mnem, "adc") || !strcmp(mnem, "sbc")) {
        if (ka == OP_IX) return 2;
        if (ka == OP_RP) return !strcmp(mnem, "add") ? 1 : 2;
    }
    if (is_alu8(mnem)) {
        int k = (kb != OP_EMPTY) ? kb : ka, ix = (kb != OP_EMPTY) ? ixb : ixa;
        if (k == OP_MEM_IX) return 5;
        if (k == OP_MEM_HL) return 3;
        if (k == OP_IMM) return 1;
        return ix ? 2 : 1;
    }
    if (!strcmp(mnem, "bit")) {
        if (kb == OP_MEM_IX) return 5;
        return kb == OP_MEM_HL ? 4 : 2;
    }
    if (!strcmp(mnem, "res") || !strcmp(mnem, "set")) {
        if (kb == OP_MEM_IX) return 7;
        return kb == OP_MEM_HL ? 6 : 2;
    }
    if (is_shift8(mnem) && ka != OP_RP) {
        if (ka == OP_MEM_IX) return 7;
        return ka == OP_MEM_HL ? 6 : 2;
    }
    if (!strcmp(mnem, "in")) {
        if (ka == OP_R8 && kb == OP_MEM_ABS) return 4;
        if (ka == OP_R8 && kb == OP_MEM_C) return 5;
        return -1;
    }
    if (!strcmp(mnem, "out")) {
        if (ka == OP_MEM_ABS && kb == OP_R8) return 5;
        if (ka == OP_MEM_C && kb == OP_R8) return 5;
        return -1;
    }
    if (!strcmp(mnem, "mul") || !strcmp(mnem, "muls"))
        return kb == OP_EMPTY ? 11 : 19;
    if (!strcmp(mnem, "div") || !strcmp(mnem, "divs"))
        return ident_eq(a, "dehl") ? 21 : 12;
    if (!strcmp(mnem, "rld") || !strcmp(mnem, "rrd"))
        return 7;
    if (!strcmp(mnem, "ld")) {
        int post = (ka == OP_MEM_HL && hl_postop(a)) || (kb == OP_MEM_HL && hl_postop(b));
        int t = -1;

        if (ka == OP_R8 && kb == OP_R8) t = (ixa || ixb) ? 2 : 1;
        else if (ka == OP_R8 && kb == OP_IMM) t = 1;
        else if (ka == OP_R8 && kb == OP_MEM_HL) t = 2;
        else if (ka == OP_MEM_HL && kb == OP_R8) t = 2;
        else if (ka == OP_MEM_HL && kb == OP_IMM) t = 3;
        else if (ka == OP_R8 && kb == OP_MEM_IX) t = 4;
        else if (ka == OP_MEM_IX && kb == OP_R8) t = 4;
        else if (ka == OP_MEM_IX && kb == OP_IMM) t = 5;
        else if (ka == OP_R8 && kb == OP_MEM_RP) t = 2;
        else if (ka == OP_MEM_RP && kb == OP_R8) t = 2;
        else if (ka == OP_R8 && kb == OP_MEM_ABS) t = 3;
        else if (ka == OP_MEM_ABS && kb == OP_R8) t = 3;
        else if ((ka == OP_R8 && kb == OP_IR) || (ka == OP_IR && kb == OP_R8)) t = 2;
        else if (ka == OP_RP && kb == OP_IMM) t = 2;
        else if (ka == OP_IX && kb == OP_IMM) t = 3;
        else if (ka == OP_RP && kb == OP_MEM_ABS) t = ident_eq(a, "hl") ? 3 : 5;
        else if (ka == OP_IX && kb == OP_MEM_ABS) t = 5;
        else if (ka == OP_MEM_ABS && kb == OP_RP) t = ident_eq(b, "hl") ? 3 : 5;
        else if (ka == OP_MEM_ABS && kb == OP_IX) t = 5;
        else if (ident_eq(a, "sp") && ident_eq(b, "hl")) t = 1;
        else if (ident_eq(a, "sp") && kb == OP_IX) t = 2;
        /* native word access through (ix+d) and (sp+d) */
        else if ((ka == OP_RP || ka == OP_IX) && (kb == OP_MEM_IX || kb == OP_MEM_SP)) t = 4;
        else if ((ka == OP_MEM_IX || ka == OP_MEM_SP) && (kb == OP_RP || kb == OP_IX)) t = 4;
        /* a pair to or from IX/IY goes through the stack: push, then pop */
        else if (ka == OP_IX && kb == OP_IX) t = 8;
        else if (ka == OP_IX && kb == OP_RP && !ident_eq(b, "sp")) t = 7;
        else if (ka == OP_RP && kb == OP_IX && !ident_eq(a, "sp")) t = 6;
        /* a register pair copy is two byte moves */
        else if (ka == OP_RP && kb == OP_RP && !ident_eq(a, "sp") && !ident_eq(b, "sp")) t = 2;
        return (t >= 0 && post) ? t + 1 : t;
    }
    return -1;
}

/* Rabbit, with 8-bit instruction fetch. The Rabbit instruction manual lists clocks for the
   R2000/R3000/R4000, which time most instructions alike; the R4000 slowed the register and (hl)
   forms of the ALU ops. The R5000 and R6000 (one table here, from the Rabbit 6000 instruction
   spreadsheet) are faster on the register and (hl) forms and one clock slower on (ix+d).
   Returns -1 for an instruction this table does not cover. */
/* A Rabbit (hl+d) operand: classify() calls it (hl), but it carries a displacement. */
static int rabbit_hl_disp(const char *s)
{
    s = skip_ws(s);
    if (strncasecmp(s, "(hl", 3) != 0)
        return 0;
    s = skip_ws(s + 3);
    if (*s != '+' && *s != '-')
        return 0;
    s = skip_ws(s + 1);
    return *s != ')' && *s != 0;
}

static int rabbit_iy_operand(const char *s)
{
    s = skip_ws(s);
    return strncasecmp(s, "(iy", 3) == 0;
}

static int rabbit_time(int cpu, const char *mnem, const char *rest, int cond, int taken)
{
    char a[64], b[64];
    const char *p = copy_op(rest, a, sizeof(a));
    int ka, kb, ixa = 0, ixb = 0;
    int r4 = (cpu == TICKS_CPU_R4K), r6 = (cpu == TICKS_CPU_R6K);

    copy_op(p, b, sizeof(b));
    ka = classify(a, &ixa);
    kb = classify(b, &ixb);

    /* The library routines z80asm calls for the instructions a Rabbit lacks: the time the emulator gives
       for the call, the routine and the return. cpi and cpd have no hardware version on any Rabbit, and the
       R2000 has no sub hl,rr; the routine for sub hl,sp is the longer. */
    if (!strcmp(mnem, "cpi") || !strcmp(mnem, "cpd"))
        return r6 ? 97 : r4 ? 104 : 98;
    if (!strcmp(mnem, "sub") && !r4 && !r6 && ident_eq(a, "hl") && kb == OP_RP)
        return ident_eq(b, "sp") ? 111 : 53;

    if (!strcmp(mnem, "nop") || !strcmp(mnem, "scf") || !strcmp(mnem, "ccf") ||
        !strcmp(mnem, "cpl") || !strcmp(mnem, "rlca") || !strcmp(mnem, "rrca") ||
        !strcmp(mnem, "rla") || !strcmp(mnem, "rra") || !strcmp(mnem, "exx"))
        return 2;
    if (!strcmp(mnem, "neg"))
        return 4;
    /* daa, rld and rrd do not exist on a Rabbit: z80asm emits a long helper sequence for each.
       They are scored at what that sequence costs, which keeps them out of chosen code. */
    if (!strcmp(mnem, "daa"))
        return r6 ? 411 : r4 ? 418 : 340;
    if (!strcmp(mnem, "rld") || !strcmp(mnem, "rrd"))
        return r6 ? 90 : r4 ? 95 : 93;
    if (!strcmp(mnem, "jp") && !cond) {
        if (ka == OP_MEM_HL) return 4;
        if (ka == OP_MEM_IX) return 6;
        return 7;
    }
    if (!strcmp(mnem, "jp"))
        return 7;
    if (!strcmp(mnem, "jr"))
        return 5;
    if (!strcmp(mnem, "djnz"))
        return r6 ? 6 : 5;
    /* There is no conditional call: z80asm emits jr !cc over a call. The jr takes 5 either way. */
    if (!strcmp(mnem, "call")) {
        int c = r6 ? 11 : 12;

        if (!cond)
            return c;
        return taken ? 5 + c : 5;
    }
    if (!strcmp(mnem, "ret"))
        return !cond ? (r6 ? 7 : 8) : (taken ? 8 : 2);
    if (!strcmp(mnem, "reti"))
        return 12;
    if (!strcmp(mnem, "rst"))
        return r6 ? 9 : 8;
    if (!strcmp(mnem, "ex")) {
        if (ka == OP_MEM_SP)
            return r6 ? 13 : 15;
        return 2;
    }
    if (!strcmp(mnem, "push"))
        return ixa ? (r6 ? 11 : 12) : (r6 ? 9 : 10);
    if (!strcmp(mnem, "pop"))
        return ixa ? 9 : 7;
    if (!strcmp(mnem, "inc") || !strcmp(mnem, "dec")) {
        if (ka == OP_MEM_HL) return r6 ? 7 : 8;
        if (ka == OP_MEM_IX) return 12;
        if (ka == OP_IX) return 4;
        if (ka != OP_R8 && ka != OP_RP) return -1;
        return 2;
    }
    if (!strcmp(mnem, "add") && ident_eq(a, "sp") && kb == OP_IMM)
        return 4;
    if (!strcmp(mnem, "add") || !strcmp(mnem, "adc") || !strcmp(mnem, "sbc")) {
        if (ka == OP_IX) return 4;
        if (ka == OP_RP) return !strcmp(mnem, "add") ? 2 : 4;
    }
    /* and/or hl,de are native; xor and sub hl,de are native from the R4000, a helper before it */
    if (ident_eq(a, "hl") && ident_eq(b, "de")) {
        if (!strcmp(mnem, "and") || !strcmp(mnem, "or")) return 2;
        if (!strcmp(mnem, "xor")) return (r4 || r6) ? 4 : 29;
        if (!strcmp(mnem, "sub")) return (r4 || r6) ? 2 : 45;
    }
    if (is_alu8(mnem)) {
        int k = (kb != OP_EMPTY) ? kb : ka;
        if (k == OP_MEM_IX) return r6 ? 10 : 9;
        if (k == OP_MEM_SP) return r6 ? 10 : -1;        /* the R6000's (sp+n) ALU forms */
        if (k == OP_MEM_HL) return (r6 || (r4 && strcmp(mnem, "and") != 0)) ? 7 : 5;
        if (k == OP_IMM) return 4;
        if (k != OP_R8) return -1;
        return (r4 || r6) ? 4 : 2;
    }
    if (!strcmp(mnem, "bit")) {
        if (kb == OP_MEM_IX) return r6 ? 12 : 10;
        if (kb != OP_MEM_HL && kb != OP_R8) return -1;
        return kb == OP_MEM_HL ? 7 : 4;
    }
    if (!strcmp(mnem, "res") || !strcmp(mnem, "set")) {
        if (kb == OP_MEM_IX) return r6 ? 14 : 13;
        if (kb != OP_MEM_HL && kb != OP_R8) return -1;
        return kb == OP_MEM_HL ? (r6 ? 9 : 10) : 4;
    }
    if (is_shift8(mnem) && ka != OP_RP) {
        if (ka == OP_MEM_IX) return r6 ? 14 : 13;
        if (ka != OP_MEM_HL && ka != OP_R8) return -1;
        return ka == OP_MEM_HL ? (r6 ? 9 : 10) : 4;
    }
    if (!strcmp(mnem, "ldi") || !strcmp(mnem, "ldd"))
        return r6 ? 9 : 10;
    if (!strcmp(mnem, "mul"))
        return 12;      /* the 6000 spreadsheet lists 3 for plain mul: a typo, mulu and mul hl,de are 12 */
    if (!strcmp(mnem, "mulu"))
        return 12;
    if (!strcmp(mnem, "ld")) {
        int t = -1;
        int post = (ka == OP_MEM_HL && hl_postop(a) && !rabbit_hl_disp(a)) ||
                   (kb == OP_MEM_HL && hl_postop(b) && !rabbit_hl_disp(b));
        int ldx = r6 ? 10 : 9, stx = 10;       /* ld r,(ix+d) and ld (ix+d),r */

        if (ka == OP_R8 && kb == OP_R8) t = (r4 || r6) ? 4 : 2;
        else if (ka == OP_R8 && kb == OP_IMM) t = 4;
        else if (ka == OP_R8 && kb == OP_MEM_HL) t = 5;
        else if (ka == OP_MEM_HL && kb == OP_R8) t = r6 ? 5 : 6;
        else if (ka == OP_MEM_HL && kb == OP_IMM) t = r6 ? 6 : 7;
        else if (ka == OP_R8 && kb == OP_MEM_IX) t = r6 ? 10 : 9;
        else if (ka == OP_MEM_IX && kb == OP_R8) t = 10;
        else if (ka == OP_MEM_IX && kb == OP_IMM) t = r6 ? 12 : 11;
        else if (ka == OP_R8 && kb == OP_MEM_RP) t = 6;
        else if (ka == OP_MEM_RP && kb == OP_R8) t = r6 ? 6 : 7;
        else if (ka == OP_R8 && kb == OP_MEM_ABS) t = 9;
        else if (ka == OP_MEM_ABS && kb == OP_R8) t = r6 ? 9 : 10;
        else if (ka == OP_RP && kb == OP_IMM) t = 6;
        else if (ka == OP_IX && kb == OP_IMM) t = 8;
        else if (ka == OP_RP && kb == OP_MEM_ABS) t = ident_eq(a, "hl") ? 11 : 13;
        else if (ka == OP_IX && kb == OP_MEM_ABS) t = 13;
        else if (ka == OP_MEM_ABS && kb == OP_RP) t = ident_eq(b, "hl") ? (r6 ? 11 : 13) : (r6 ? 13 : 15);
        else if (ka == OP_MEM_ABS && kb == OP_IX) t = r6 ? 13 : 15;
        else if (ident_eq(a, "sp") && ident_eq(b, "hl")) t = 2;
        else if (ident_eq(a, "sp") && kb == OP_IX) t = 4;
        else if (ka == OP_RP && !ident_eq(a, "hl") && !ident_eq(a, "sp") && kb == OP_MEM_IX) t = 2 * ldx;
        else if (ka == OP_MEM_IX && kb == OP_RP && !ident_eq(b, "hl") && !ident_eq(b, "sp")) t = 2 * stx;
        /* (iy+d) takes the 2-clock prefix that (ix+d) does not */
        else if (ident_eq(a, "hl") && kb == OP_MEM_IX)
            t = (r6 ? 10 : 9) + (rabbit_iy_operand(b) ? 2 : 0);
        else if (ka == OP_MEM_IX && ident_eq(b, "hl"))
            t = (r6 ? 10 : 11) + (rabbit_iy_operand(a) ? 2 : 0);
        else if (ident_eq(a, "hl") && kb == OP_MEM_HL && rabbit_hl_disp(b)) t = r6 ? 12 : 11;
        else if (ka == OP_MEM_HL && rabbit_hl_disp(a) && ident_eq(b, "hl")) t = r6 ? 12 : 13;
        else if (ident_eq(a, "hl") && kb == OP_MEM_SP) t = r6 ? 10 : 9;
        else if (ka == OP_MEM_SP && ident_eq(b, "hl")) t = r6 ? 10 : 11;
        else if (ka == OP_IX && kb == OP_MEM_SP) t = r6 ? 12 : 11;
        else if (ka == OP_MEM_SP && kb == OP_IX) t = r6 ? 12 : 13;
        /* a pair to or from IX/IY: native for hl, otherwise through the stack */
        else if (ka == OP_IX && kb == OP_IX) t = (r6 ? 11 : 12) + 9;
        else if (ka == OP_IX && kb == OP_RP && !ident_eq(b, "sp"))
            t = ident_eq(b, "hl") ? 4 : (r6 ? 9 : 10) + 9;
        else if (ka == OP_RP && kb == OP_IX && !ident_eq(a, "sp"))
            t = ident_eq(a, "hl") ? 4 : (r6 ? 11 : 12) + 7;
        /* ld de,hl, ld hl,bc and their kin are native from the R4000; elsewhere two byte moves */
        else if (ka == OP_RP && kb == OP_RP && !ident_eq(a, "sp") && !ident_eq(b, "sp")) {
            int native = (r4 || r6) &&
                ((ident_eq(b, "hl") && (ident_eq(a, "bc") || ident_eq(a, "de"))) ||
                 (ident_eq(a, "hl") && (ident_eq(b, "bc") || ident_eq(b, "de"))));
            t = native ? 2 : ((r4 || r6) ? 8 : 4);
        }
        return (t >= 0 && post) ? t + 2 : t;
    }
    return -1;
}

/* Z80, Z80N, Z180, Rabbit. Halt, jp (hl)/(ix)/(iy), and unknown set *fallback. */
static int ticks_z80ish_base(int cpu, const char *mnem, const char *rest,
                        int cond, int indirect, int backward, int *fallback)
{
    int taken = backward || !cond;
    char a[64], b[64];
    int ka, kb, ixa = 0, ixb = 0, t;
    const char *p;

    if (strcmp(mnem, "halt") == 0)
        return set_fb(fallback, 4);
    if ((strcmp(mnem, "jp") == 0) && indirect) {
        p = skip_ws(rest);
        if (*p == '(')
            p++;
        return set_fb(fallback, (ident_eq(p, "ix") || ident_eq(p, "iy")) ? 8 : 4);
    }
    if (cpu == TICKS_CPU_Z180) {
        t = ticks_z180_ext(mnem, rest, fallback);
        if (t >= 0)
            return t;
    } else if (cpu == TICKS_CPU_Z80N) {
        t = ticks_z80n_ext(mnem, rest);
        if (t >= 0)
            return t;
    }
    if (strcmp(mnem, "call") == 0)
        return cond ? pick(taken, 17, 10) : 17;
    if (strcmp(mnem, "rst") == 0)
        return 11;
    if (strcmp(mnem, "ret") == 0)
        return cond ? pick(taken, 11, 5) : 10;
    if (strcmp(mnem, "reti") == 0 || strcmp(mnem, "retn") == 0)
        return 14;
    if (strcmp(mnem, "jp") == 0)
        return 10;
    if (strcmp(mnem, "jr") == 0)
        return cond ? pick(taken, 12, 7) : 12;
    if (strcmp(mnem, "djnz") == 0)
        return pick(taken, 13, 8);
    if (strcmp(mnem, "push") == 0) {
        classify(rest, &ixa);
        return ixa ? 15 : 11;
    }
    if (strcmp(mnem, "pop") == 0) {
        classify(rest, &ixa);
        return ixa ? 14 : 10;
    }
    if (strcmp(mnem, "exx") == 0 || strcmp(mnem, "nop") == 0 ||
        strcmp(mnem, "di") == 0 || strcmp(mnem, "ei") == 0 ||
        strcmp(mnem, "scf") == 0 || strcmp(mnem, "ccf") == 0 ||
        strcmp(mnem, "cpl") == 0 || strcmp(mnem, "daa") == 0 ||
        strcmp(mnem, "rlca") == 0 || strcmp(mnem, "rrca") == 0 ||
        strcmp(mnem, "rla") == 0 || strcmp(mnem, "rra") == 0)
        return 4;
    if (cpu_is_rabbit(cpu) && strcmp(mnem, "bool") == 0)
        return 2;
    if (cpu_is_rabbit(cpu) &&
        (strcmp(mnem, "ipset") == 0 || strcmp(mnem, "ipres") == 0))
        return 4;
    if (strcmp(mnem, "neg") == 0)
        return 8;
    if (strcmp(mnem, "im") == 0)
        return 8;
    if (strcmp(mnem, "rld") == 0 || strcmp(mnem, "rrd") == 0)
        return 18;
    if (strcmp(mnem, "ex") == 0)
        return ticks_ex(cpu, rest);
    if (ticks_xfer_once(mnem))
        return 16;
    if (strcmp(mnem, "ini") == 0 || strcmp(mnem, "ind") == 0 ||
        strcmp(mnem, "outi") == 0 || strcmp(mnem, "outd") == 0)
        return 16;
    if (strcmp(mnem, "inir") == 0 || strcmp(mnem, "indr") == 0 ||
        strcmp(mnem, "otir") == 0 || strcmp(mnem, "otdr") == 0)
        return 16;
    if (strcmp(mnem, "in") == 0 || strcmp(mnem, "out") == 0) {
        p = copy_op(rest, a, sizeof(a));
        copy_op(p, b, sizeof(b));
        ka = classify(a, NULL);
        kb = classify(b, NULL);
        if (ka == OP_MEM_C || kb == OP_MEM_C)
            return 12;
        return 11;
    }

    p = copy_op(rest, a, sizeof(a));
    copy_op(p, b, sizeof(b));
    ka = classify(a, &ixa);
    kb = classify(b, &ixb);

    if (strcmp(mnem, "ld") == 0) {
        t = ticks_z80_ld(cpu, a, b, ka, kb, ixa, ixb);
        return t;
    }
    if (strcmp(mnem, "inc") == 0 || strcmp(mnem, "dec") == 0)
        return ticks_z80_incdec(ka, ixa);
    if (strcmp(mnem, "add") == 0 || strcmp(mnem, "adc") == 0 ||
        strcmp(mnem, "sbc") == 0) {
        if (ka == OP_RP || ka == OP_IX) {
            if (strcmp(mnem, "add") == 0 && ident_eq(a, "sp") && kb == OP_IMM)
                return cpu_is_rabbit(cpu) ? 4 : -1;
            /* add hl,a / add hl,imm16 are CPU extras, not add hl,rr. */
            if (kb == OP_R8 || kb == OP_IMM)
                return -1;
            if (strcmp(mnem, "add") == 0)
                return (ka == OP_IX) ? 15 : 11;
            return 15; /* adc/sbc hl,rp */
        }
    }
    if (is_alu8(mnem)) {
        t = ticks_z80_alu8(kb != OP_EMPTY ? kb : ka,
                           kb != OP_EMPTY ? ixb : ixa);
        return t;
    }
    if (strcmp(mnem, "bit") == 0)
        return (kb == OP_MEM_IX) ? 20 : (kb == OP_MEM_HL ? 12 : 8);
    if (strcmp(mnem, "res") == 0 || strcmp(mnem, "set") == 0)
        return (kb == OP_MEM_IX) ? 23 : (kb == OP_MEM_HL ? 15 : 8);
    if (is_shift8(mnem)) {
        if (ka == OP_MEM_IX)
            return 23;
        if (ka == OP_MEM_HL)
            return 15;
        if (ka == OP_RP)
            return ticks_rp_shift(cpu, mnem, a);
        if (ka == OP_R8)
            return 8;
        return -1;
    }
    return -1;
}

/* Z180 T-states as the change from the Z80 time of the same instruction, measured in
   z88dk-ticks.  Register-register, push of a pair, the 16-bit stores of HL and A, and the
   9-bit forms with no memory operand are the same as the Z80. */
static int z180_delta(const char *mnem, const char *rest, int cond, int taken)
{
    char a[64], b[64];
    const char *p = copy_op(rest, a, sizeof(a));
    int ka, kb, ixa = 0, ixb = 0, m_hl_a, m_hl_b;

    copy_op(p, b, sizeof(b));
    ka = classify(a, &ixa);
    kb = classify(b, &ixb);
    m_hl_a = (ka == OP_MEM_HL);
    m_hl_b = (kb == OP_MEM_HL);

    if (!strcmp(mnem, "jp"))
        return (!cond || taken) ? -1 : -4;
    if (!strcmp(mnem, "jr"))
        return (!cond || taken) ? -4 : -1;
    if (!strcmp(mnem, "djnz"))
        return taken ? -4 : -1;
    if (!strcmp(mnem, "call"))
        return (!cond || taken) ? -1 : -4;
    if (!strcmp(mnem, "ret"))
        return !cond ? -1 : (taken ? -1 : 0);
    if (!strcmp(mnem, "reti") || !strcmp(mnem, "retn") || !strcmp(mnem, "im"))
        return -2;
    if (!strcmp(mnem, "di") || !strcmp(mnem, "ei"))
        return -1;
    if (!strcmp(mnem, "ini") || !strcmp(mnem, "ind") || !strcmp(mnem, "outi") ||
        !strcmp(mnem, "outd"))
        return -4;
    if (!strcmp(mnem, "nop") || !strcmp(mnem, "exx") || !strcmp(mnem, "scf") ||
        !strcmp(mnem, "ccf") || !strcmp(mnem, "cpl") || !strcmp(mnem, "rlca") ||
        !strcmp(mnem, "rrca") || !strcmp(mnem, "rla") || !strcmp(mnem, "rra"))
        return -1;
    if (!strcmp(mnem, "neg") || !strcmp(mnem, "rld") || !strcmp(mnem, "rrd"))
        return -2;
    if (!strcmp(mnem, "ldi") || !strcmp(mnem, "ldd") || !strcmp(mnem, "cpi") ||
        !strcmp(mnem, "cpd"))
        return -4;
    if (!strcmp(mnem, "push"))
        return ixa ? -1 : 0;
    if (!strcmp(mnem, "pop"))
        return ixa ? -2 : (ident_eq(a, "af") || ka == OP_RP ? -1 : 0);
    if (!strcmp(mnem, "ex")) {
        if (ka == OP_MEM_SP)
            return ixb ? -4 : -3;
        return ident_eq(a, "de") ? -1 : 0;
    }
    if (!strcmp(mnem, "inc") || !strcmp(mnem, "dec")) {
        if (ka == OP_MEM_IX) return -5;
        if (ka == OP_MEM_HL) return -1;
        if (ka == OP_IX) return -3;
        if (ka == OP_RP) return -2;
        return 0;
    }
    if (!strcmp(mnem, "add") || !strcmp(mnem, "adc") || !strcmp(mnem, "sbc")) {
        if (ka == OP_IX) return -5;
        if (ka == OP_RP) return !strcmp(mnem, "add") ? -4 : -5;
        if (kb == OP_MEM_IX) return -5;
        return kb == OP_R8 ? 0 : -1;
    }
    if (is_alu8(mnem)) {
        int k = (kb != OP_EMPTY) ? kb : ka;
        if (k == OP_MEM_IX) return -5;
        return k == OP_R8 ? 0 : -1;
    }
    if (!strcmp(mnem, "bit")) {
        if (kb == OP_MEM_IX) return -5;
        return m_hl_b ? -3 : -2;
    }
    if (!strcmp(mnem, "res") || !strcmp(mnem, "set")) {
        if (kb == OP_MEM_IX) return -4;
        return m_hl_b ? -2 : -1;
    }
    if (is_shift8(mnem) && ka != OP_RP) {
        if (ka == OP_MEM_IX) return -4;
        return m_hl_a ? -2 : -1;
    }
    if (!strcmp(mnem, "in") || !strcmp(mnem, "out")) {
        if (ka == OP_MEM_C || kb == OP_MEM_C)
            return !strcmp(mnem, "in") ? -3 : -2;
        return !strcmp(mnem, "in") ? -2 : -1;
    }
    if (!strcmp(mnem, "ld")) {
        if (ka == OP_R8 && kb == OP_R8) return 0;
        if (ka == OP_R8 && kb == OP_IMM) return -1;
        if (ka == OP_R8 && kb == OP_MEM_HL) return hl_postop(b) ? -3 : -1;
        if (ka == OP_MEM_HL && kb == OP_R8) return hl_postop(a) ? -2 : 0;
        if (ka == OP_MEM_HL && kb == OP_IMM) return -1;
        /* A pair to or from IX/IY is push then pop: 14 + 12 where the Z80 has 11 + 14. */
        if ((ka == OP_IX && kb == OP_RP && !ident_eq(b, "sp")) ||
            (ka == OP_RP && kb == OP_IX && !ident_eq(a, "sp"))) return -2;
        if (ka == OP_IX && kb == OP_IX) return -3;
        /* ld rr,(ix+d) and ld (ix+d),rr are two byte accesses. */
        if (ka == OP_RP && kb == OP_MEM_IX) return -10;
        if (ka == OP_MEM_IX && kb == OP_RP) return -8;
        if (ka == OP_R8 && kb == OP_MEM_IX) return -5;
        if (ka == OP_MEM_IX) return -4;
        if (ka == OP_R8 && kb == OP_MEM_RP) return -1;
        if (ka == OP_MEM_RP) return 0;
        if (ka == OP_R8 && kb == OP_MEM_ABS) return -1;
        if (ka == OP_MEM_ABS && kb == OP_R8) return 0;
        if ((ka == OP_R8 && kb == OP_IR) || (ka == OP_IR && kb == OP_R8)) return -3;
        if (ka == OP_RP && kb == OP_IMM) return -1;
        if (ka == OP_IX && kb == OP_IMM) return -2;
        if (ka == OP_RP && kb == OP_MEM_ABS) return ident_eq(a, "hl") ? -1 : -2;
        if (ka == OP_IX && kb == OP_MEM_ABS) return -2;
        if (ka == OP_MEM_ABS && kb == OP_RP) return ident_eq(b, "hl") ? 0 : -1;
        if (ka == OP_MEM_ABS && kb == OP_IX) return -1;
        if (ident_eq(a, "sp") && ident_eq(b, "hl")) return -2;
        if (ident_eq(a, "sp") && kb == OP_IX) return -3;
    }
    return 0;
}

/* R800: the "R800" column of the instruction table at https://map.grauw.nl/resources/z80instr.php,
   in R800 clocks (the rows come from r800_tab.py), keyed by operand classes: r (a-l), p (an index half), ix (ix or iy), (ix+o),
   n and nn (an 8 and a 16-bit immediate), o (a jump offset), b (a bit number), cc (a condition),
   (n) and (nn) (a port or an address), ir (i or r). The first time is for a taken branch or an
   instruction with one time, the second for a branch not taken. The table lists no time for the
   repeat of a block instruction at its end, so one time is used. */
static const struct { const char *sig; unsigned char taken, not_taken; } r800_tab[] = {
    { "adc hl,bc", 2, 2 },
    { "adc hl,de", 2, 2 },
    { "adc hl,hl", 2, 2 },
    { "adc hl,sp", 2, 2 },
    { "adc r,(hl)", 2, 2 },
    { "adc r,(ix+o)", 5, 5 },
    { "adc r,n", 2, 2 },
    { "adc r,p", 2, 2 },
    { "adc r,r", 1, 1 },
    { "add hl,bc", 1, 1 },
    { "add hl,de", 1, 1 },
    { "add hl,hl", 1, 1 },
    { "add hl,sp", 1, 1 },
    { "add ix,bc", 2, 2 },
    { "add ix,de", 2, 2 },
    { "add ix,ix", 2, 2 },
    { "add ix,sp", 2, 2 },
    { "add r,(hl)", 2, 2 },
    { "add r,(ix+o)", 5, 5 },
    { "add r,n", 2, 2 },
    { "add r,p", 2, 2 },
    { "add r,r", 1, 1 },
    { "and (hl)", 2, 2 },
    { "and (ix+o)", 5, 5 },
    { "and n", 2, 2 },
    { "and p", 2, 2 },
    { "and r", 1, 1 },
    { "bit b,(hl)", 3, 3 },
    { "bit b,(ix+o)", 5, 5 },
    { "bit b,r", 2, 2 },
    { "call cc,nn", 5, 3 },
    { "call nn", 5, 5 },
    { "ccf", 1, 1 },
    { "cp (hl)", 2, 2 },
    { "cp (ix+o)", 5, 5 },
    { "cp n", 2, 2 },
    { "cp p", 2, 2 },
    { "cp r", 1, 1 },
    { "cpd", 4, 4 },
    { "cpdr", 5, 5 },
    { "cpi", 4, 4 },
    { "cpir", 5, 5 },
    { "cpl", 1, 1 },
    { "daa", 1, 1 },
    { "dec (hl)", 4, 4 },
    { "dec (ix+o)", 7, 7 },
    { "dec bc", 1, 1 },
    { "dec de", 1, 1 },
    { "dec hl", 1, 1 },
    { "dec ix", 2, 2 },
    { "dec p", 2, 2 },
    { "dec r", 1, 1 },
    { "dec sp", 1, 1 },
    { "di", 2, 2 },
    { "djnz o", 3, 2 },
    { "ei", 1, 1 },
    { "ex (sp),hl", 5, 5 },
    { "ex (sp),ix", 6, 6 },
    { "ex af,af'", 1, 1 },
    { "ex de,hl", 1, 1 },
    { "exx", 1, 1 },
    { "halt", 2, 2 },
    { "im n", 3, 3 },
    { "in r,(c)", 3, 3 },
    { "in r,(n)", 3, 3 },
    { "inc (hl)", 4, 4 },
    { "inc (ix+o)", 7, 7 },
    { "inc bc", 1, 1 },
    { "inc de", 1, 1 },
    { "inc hl", 1, 1 },
    { "inc ix", 2, 2 },
    { "inc p", 2, 2 },
    { "inc r", 1, 1 },
    { "inc sp", 1, 1 },
    { "ind", 4, 4 },
    { "indr", 4, 3 },
    { "ini", 4, 4 },
    { "inir", 4, 3 },
    { "jp (hl)", 1, 1 },
    { "jp (ix)", 2, 2 },
    { "jp cc,nn", 3, 3 },
    { "jp nn", 3, 3 },
    { "jr cc,o", 3, 2 },
    { "jr o", 3, 3 },
    { "ld (bc),r", 2, 2 },
    { "ld (de),r", 2, 2 },
    { "ld (hl),n", 3, 3 },
    { "ld (hl),r", 2, 2 },
    { "ld (ix+o),n", 5, 5 },
    { "ld (ix+o),r", 5, 5 },
    { "ld (nn),bc", 6, 6 },
    { "ld (nn),de", 6, 6 },
    { "ld (nn),hl", 5, 5 },
    { "ld (nn),ix", 6, 6 },
    { "ld (nn),r", 4, 4 },
    { "ld (nn),sp", 6, 6 },
    { "ld bc,(nn)", 6, 6 },
    { "ld bc,nn", 3, 3 },
    { "ld de,(nn)", 6, 6 },
    { "ld de,nn", 3, 3 },
    { "ld hl,(nn)", 5, 5 },
    { "ld hl,nn", 3, 3 },
    { "ld ir,r", 2, 2 },
    { "ld ix,(nn)", 6, 6 },
    { "ld ix,nn", 4, 4 },
    { "ld p,n", 3, 3 },
    { "ld p,p", 2, 2 },
    { "ld r,(bc)", 2, 2 },
    { "ld r,(de)", 2, 2 },
    { "ld r,(hl)", 2, 2 },
    { "ld r,(ix+o)", 5, 5 },
    { "ld r,(nn)", 4, 4 },
    { "ld r,ir", 2, 2 },
    { "ld r,n", 2, 2 },
    { "ld r,p", 2, 2 },
    { "ld r,r", 1, 1 },
    { "ld sp,(nn)", 6, 6 },
    { "ld sp,hl", 1, 1 },
    { "ld sp,ix", 2, 2 },
    { "ld sp,nn", 3, 3 },
    { "ldd", 4, 4 },
    { "lddr", 4, 4 },
    { "ldi", 4, 4 },
    { "ldir", 4, 4 },
    { "mulub r,r", 14, 14 },
    { "muluw hl,bc", 36, 36 },
    { "muluw hl,sp", 36, 36 },
    { "neg", 2, 2 },
    { "nop", 1, 1 },
    { "or (hl)", 2, 2 },
    { "or (ix+o)", 5, 5 },
    { "or n", 2, 2 },
    { "or p", 2, 2 },
    { "or r", 1, 1 },
    { "otdr", 4, 3 },
    { "otir", 4, 3 },
    { "out (c),r", 3, 3 },
    { "out (n),r", 3, 3 },
    { "outd", 4, 4 },
    { "outi", 4, 4 },
    { "pop af", 3, 3 },
    { "pop bc", 3, 3 },
    { "pop de", 3, 3 },
    { "pop hl", 3, 3 },
    { "pop ix", 4, 4 },
    { "push af", 4, 4 },
    { "push bc", 4, 4 },
    { "push de", 4, 4 },
    { "push hl", 4, 4 },
    { "push ix", 5, 5 },
    { "res b,(hl)", 5, 5 },
    { "res b,(ix+o)", 7, 7 },
    { "res b,r", 2, 2 },
    { "ret", 3, 3 },
    { "ret cc", 3, 1 },
    { "reti", 5, 5 },
    { "retn", 5, 5 },
    { "rl (hl)", 5, 5 },
    { "rl (ix+o)", 7, 7 },
    { "rl r", 2, 2 },
    { "rla", 1, 1 },
    { "rlc (hl)", 5, 5 },
    { "rlc (ix+o)", 7, 7 },
    { "rlc r", 2, 2 },
    { "rlca", 1, 1 },
    { "rld", 5, 5 },
    { "rr (hl)", 5, 5 },
    { "rr (ix+o)", 7, 7 },
    { "rr r", 2, 2 },
    { "rra", 1, 1 },
    { "rrc (hl)", 5, 5 },
    { "rrc (ix+o)", 7, 7 },
    { "rrc r", 2, 2 },
    { "rrca", 1, 1 },
    { "rrd", 5, 5 },
    { "rst n", 4, 4 },
    { "sbc hl,bc", 2, 2 },
    { "sbc hl,de", 2, 2 },
    { "sbc hl,hl", 2, 2 },
    { "sbc hl,sp", 2, 2 },
    { "sbc r,(hl)", 2, 2 },
    { "sbc r,(ix+o)", 5, 5 },
    { "sbc r,n", 2, 2 },
    { "sbc r,p", 2, 2 },
    { "sbc r,r", 1, 1 },
    { "scf", 1, 1 },
    { "set b,(hl)", 5, 5 },
    { "set b,(ix+o)", 7, 7 },
    { "set b,r", 2, 2 },
    { "sla (hl)", 5, 5 },
    { "sla (ix+o)", 7, 7 },
    { "sla r", 2, 2 },
    { "sra (hl)", 5, 5 },
    { "sra (ix+o)", 7, 7 },
    { "sra r", 2, 2 },
    { "srl (hl)", 5, 5 },
    { "srl (ix+o)", 7, 7 },
    { "srl r", 2, 2 },
    { "sub (hl)", 2, 2 },
    { "sub (ix+o)", 5, 5 },
    { "sub n", 2, 2 },
    { "sub p", 2, 2 },
    { "sub r", 1, 1 },
    { "xor (hl)", 2, 2 },
    { "xor (ix+o)", 5, 5 },
    { "xor n", 2, 2 },
    { "xor p", 2, 2 },
    { "xor r", 1, 1 },
};

/* One operand of an R800 instruction as the class the table uses. */
static void r800_class(const char *mnem, const char *tok, int i, int n, int other, char *out, size_t sz)
{
    int ix = 0, k = classify(tok, &ix);
    const char *s = "n";

    if (n == 2 && i == 0 && (!strcmp(mnem, "jp") || !strcmp(mnem, "call") || !strcmp(mnem, "jr")) &&
        is_cc_token(tok, strlen(tok)))
        s = "cc";
    else if (n == 1 && !strcmp(mnem, "ret") && is_cc_token(tok, strlen(tok)))
        s = "cc";
    else if (k == OP_R8)
        s = ix ? "p" : "r";
    else if (k == OP_IR)
        s = "ir";
    else if (k == OP_RP)
        s = tok;
    else if (k == OP_IX)
        s = "ix";
    else if (k == OP_MEM_IX)
        s = !strcmp(mnem, "jp") ? "(ix)" : "(ix+o)";
    else if (k == OP_MEM_HL)
        s = "(hl)";
    else if (k == OP_MEM_RP || k == OP_MEM_SP || k == OP_MEM_C)
        s = tok;
    else if (k == OP_MEM_ABS)
        s = (!strcmp(mnem, "in") || !strcmp(mnem, "out")) ? "(n)" : "(nn)";
    else if (!strcmp(mnem, "jr") || !strcmp(mnem, "djnz"))
        s = "o";
    else if (!strcmp(mnem, "jp") || !strcmp(mnem, "call"))
        s = "nn";
    else if ((!strcmp(mnem, "bit") || !strcmp(mnem, "res") || !strcmp(mnem, "set")) && i == 0)
        s = "b";
    else if (other == OP_RP || other == OP_IX)
        s = "nn";
    snprintf(out, sz, "%s", s);
}

static int r800_time(const char *mnem, const char *rest, int taken)
{
    char t[2][64], c[2][16], sig[64];
    const char *p = rest;
    int n = 0, k[2] = { OP_EMPTY, OP_EMPTY }, i;

    /* The operands end at a comment or the end of the line (callers pass fgets lines). */
    while (n < 2 && *skip_ws(p) && *skip_ws(p) != ';' && *skip_ws(p) != '\n') {
        p = copy_op(p, t[n], sizeof(t[n]));
        k[n] = classify(t[n], NULL);
        n++;
    }
    /* sub a,b is sub b */
    if (n == 2 && ident_eq(t[0], "a") &&
        (!strcmp(mnem, "sub") || !strcmp(mnem, "and") || !strcmp(mnem, "or") ||
         !strcmp(mnem, "xor") || !strcmp(mnem, "cp"))) {
        memcpy(t[0], t[1], sizeof(t[0]));
        k[0] = k[1];
        n = 1;
    }
    /* What z80asm makes of the word forms the R800 does not have: two byte moves. */
    if (n == 2 && !strcmp(mnem, "ld")) {
        int w0 = ident_eq(t[0], "bc") || ident_eq(t[0], "de") || ident_eq(t[0], "hl");
        int w1 = ident_eq(t[1], "bc") || ident_eq(t[1], "de") || ident_eq(t[1], "hl");

        if ((w0 && k[1] == OP_MEM_IX) || (k[0] == OP_MEM_IX && w1))
            return 10;                              /* ld l,(ix+d) ; ld h,(ix+d+1) */
        if (w0 && w1)
            return 2;                               /* ld h,d ; ld l,e */
    }
    if (n == 2 && !strcmp(mnem, "muluw") && ident_eq(t[0], "hl") && ident_eq(t[1], "de"))
        return 36;
    /* ld a,(hl+) is ld a,(hl) and inc hl. */
    if (n == 2 && !strcmp(mnem, "ld") && hl_postop(t[0]) != hl_postop(t[1]) &&
        (k[0] == OP_R8 || k[1] == OP_R8))
        return 3;
    /* A pair to or from IX/IY: two moves of the halves for bc and de, push and pop for hl and ix. */
    if (n == 2 && !strcmp(mnem, "ld")) {
        int h0 = ident_eq(t[0], "hl"), h1 = ident_eq(t[1], "hl");
        int bd0 = ident_eq(t[0], "bc") || ident_eq(t[0], "de"), bd1 = ident_eq(t[1], "bc") || ident_eq(t[1], "de");

        if (k[0] == OP_IX && k[1] == OP_IX)
            return 9;
        if ((k[0] == OP_IX && bd1) || (bd0 && k[1] == OP_IX))
            return 4;
        if ((k[0] == OP_IX && h1) || (h0 && k[1] == OP_IX))
            return 8;
    }
    for (i = 0; i < n; i++)
        r800_class(mnem, t[i], i, n, k[1 - i], c[i], sizeof(c[i]));
    snprintf(sig, sizeof(sig), "%s%s%s%s%s", mnem, n ? " " : "", n > 0 ? c[0] : "", n > 1 ? "," : "",
             n > 1 ? c[1] : "");
    for (i = 0; i < (int)(sizeof(r800_tab) / sizeof(r800_tab[0])); i++)
        if (!strcmp(r800_tab[i].sig, sig))
            return taken ? r800_tab[i].taken : r800_tab[i].not_taken;
    return -1;
}

static int ticks_z80ish(int cpu, const char *mnem, const char *rest,
                        int cond, int indirect, int backward, int *fallback)
{
    int t;

    if (cpu == TICKS_CPU_EZ80 && strcmp(mnem, "halt") != 0 && !indirect) {
        t = ez80_time(mnem, rest, cond, backward || !cond);
        if (t >= 0)
            return t;
    }
    if (cpu_is_rabbit(cpu) && strcmp(mnem, "halt") != 0) {
        t = rabbit_time(cpu, mnem, rest, cond, backward || !cond);
        if (t >= 0)
            return t;
#ifdef TICKS_DIAG
        fprintf(stderr, "RABBIT-UNCOVERED %s %s\n", mnem, rest);
#endif
    }
    if (cpu == TICKS_CPU_R800) {
        t = r800_time(mnem, rest, backward || !cond);
        if (t >= 0)
            return t;
#ifdef TICKS_DIAG
        fprintf(stderr, "R800-UNCOVERED %s %s\n", mnem, rest);
#endif
    }
    if (cpu == TICKS_CPU_KC160 && strcmp(mnem, "halt") != 0) {
        t = kc160_time(mnem, rest, cond, backward || !cond);
        if (t >= 0)
            return t;
    }
    /* An instruction the KC160 table does not cover is scored with the Z180 times. */
    t = ticks_z80ish_base(cpu == TICKS_CPU_KC160 ? TICKS_CPU_Z180 : cpu, mnem, rest, cond,
                          indirect, backward, fallback);

    if ((cpu == TICKS_CPU_Z180 || cpu == TICKS_CPU_KC160) && t > 0)
        t += z180_delta(mnem, rest, cond, backward || !cond);
    return t;
}

static int ticks_808x_ld(int cpu, int ka, int kb, const char *a, const char *b)
{
    int i8085 = (cpu == TICKS_CPU_8085);
    /* LHLX / SHLX. 8085 ldsi/ldhi are not VM1 ops (those bytes are prefixes). */
    if (i8085 && ident_eq(a, "de") &&
        (plus_off_base(b, "sp") || plus_off_base(b, "hl")))
        return 10;
    if ((i8085 || cpu == TICKS_CPU_VM1) &&
        ident_eq(a, "hl") && kb == OP_MEM_RP && mem_rp_is(b, "de"))
        return 10;
    if ((i8085 || cpu == TICKS_CPU_VM1) &&
        ka == OP_MEM_RP && mem_rp_is(a, "de") && ident_eq(b, "hl"))
        return 10;

    if (ka == OP_R8 && kb == OP_R8)
        return i8085 ? 4 : 5;
    if (ka == OP_R8 && kb == OP_IMM)
        return 7;
    if (ka == OP_R8 && kb == OP_MEM_HL)
        return 7;
    if (ka == OP_MEM_HL && kb == OP_R8)
        return 7;
    if (ka == OP_MEM_HL && kb == OP_IMM)
        return 10;
    if (ka == OP_R8 && kb == OP_MEM_RP)
        return 7;
    if (ka == OP_MEM_RP && kb == OP_R8)
        return 7;
    if (ka == OP_R8 && kb == OP_MEM_ABS)
        return 13;
    if (ka == OP_MEM_ABS && kb == OP_R8)
        return 13;
    if (ka == OP_RP && kb == OP_IMM)
        return 10;
    if (ka == OP_RP && kb == OP_MEM_ABS)
        return rp_is_hl(a) ? 16 : 13;
    if (ka == OP_MEM_ABS && kb == OP_RP)
        return rp_is_hl(b) ? 16 : 13;
    if (ka == OP_RP && kb == OP_RP && rp_copy_ok(a, b))
        return ticks_rp_copy(cpu);
    if (ka == OP_RP && ident_eq(a, "sp") && kb == OP_RP && rp_is_hl(b))
        return i8085 ? 6 : 5;
    {
        int t = ticks_ld_word(cpu, ka, kb, a, b);
        if (t >= 0)
            return t;
    }
    return -1;
}

/* 8085 extras. Zilog names. Intel dsub/rdel/ldsi/lhlx are not matched. */
static int ticks_8085_ext(const char *mnem, const char *rest, int backward)
{
    char a[64], b[64];
    const char *p;

    if (strcmp(mnem, "rstv") == 0)
        return pick(backward, 12, 6);
    if (strcmp(mnem, "rst") == 0 && ident_eq(rest, "v"))
        return pick(backward, 12, 6);
    if (strcmp(mnem, "rim") == 0 || strcmp(mnem, "sim") == 0)
        return 4;
    p = copy_op(rest, a, sizeof(a));
    copy_op(p, b, sizeof(b));
    if (strcmp(mnem, "sub") == 0 && ident_eq(a, "hl") && ident_eq(b, "bc"))
        return 10;
    if (is_shift8(mnem))
        return ticks_rp_shift(TICKS_CPU_8085, mnem, a);
    return -1;
}

static int is_bc_de(const char *s)
{
    return ident_eq(s, "bc") || ident_eq(s, "de");
}

static int is_rp_tok(const char *s)
{
    return ident_eq(s, "bc") || ident_eq(s, "de") ||
           ident_eq(s, "hl") || ident_eq(s, "sp");
}

/* ANX / ORX / XRX: ld (hl),and (hl) and the or / xor forms. */
static int vm1_mem_alu(const char *b)
{
    b = skip_ws(b);
    if (strncmp(b, "and", 3) == 0)
        b += 3;
    else if (strncmp(b, "xor", 3) == 0)
        b += 3;
    else if (strncmp(b, "or", 2) == 0)
        b += 2;
    else
        return 0;
    return mem_rp_is(skip_ws(b), "hl");
}

/* RS prefix: hl' / h' / l' / (hl'). Each prefix byte is +4 T. */
static int vm1_has_rs(const char *rest)
{
    const char *p;

    for (p = rest; *p && *p != ';' && *p != '\n'; p++) {
        if (*p == '\'')
            return 1;
    }
    return 0;
}

/* VM1 extras. Zilog names. Intel dsub/lhlx/anx are not matched.
 * CS forms (adc/sbc/cpc hl,rp) are 10 T plus the 4 T prefix.
 * RS on an operand is added by the caller. */
static int ticks_vm1_ext(const char *mnem, const char *rest)
{
    char a[64], b[64];
    const char *p;

    if (strcmp(mnem, "smf0") == 0)
        return 8;
    if (strcmp(mnem, "smf1") == 0)
        return 9;
    p = copy_op(rest, a, sizeof(a));
    copy_op(p, b, sizeof(b));
    if (strcmp(mnem, "cpc") == 0 && ident_eq(a, "hl") && is_bc_de(b))
        return 14;
    if (strcmp(mnem, "adc") == 0 && ident_eq(a, "hl") && is_rp_tok(b))
        return 14;
    if (strcmp(mnem, "sbc") == 0 && ident_eq(a, "hl") && is_bc_de(b))
        return 14;
    if (strcmp(mnem, "sub") == 0 && ident_eq(a, "hl") && is_bc_de(b))
        return 10;
    if (strcmp(mnem, "cp") == 0 && ident_eq(a, "hl") && is_bc_de(b))
        return 10;
    if (strcmp(mnem, "ld") == 0 && mem_rp_is(a, "hl") && vm1_mem_alu(b))
        return 10;
    return -1;
}

/* 8080 / 8085 / VM1. No IX/IY. Halt and jp (hl) set *fallback.
 * VM1 uses 8080 base times. Each RS prefix byte is +4 T. */
/* The instructions z80asm replaces on the 8080, 8085, vm1 and gbz80, with a call to a routine of its
   library (adc hl,bc; ldi; rld) or with an inline sequence (neg; ld bc,(nn)). The routines run longer
   or shorter with the flags, and the compiler is not known to emit them, so each is one figure: the time
   the emulator gives for the instruction, call and return included, with the carry clear, which is the
   shortest path in the header of each routine's source. Vm1 takes the 8080's, except where it has the
   instruction itself. rrd, the one the emulator has not timed, is the shortest in its routine's header. */
static const struct { const char *sig; unsigned short i8080, i8085, gb; } emulated_tab[] = {
    { "adc hl,bc",  47,  48,  36 }, { "adc hl,de",  47,  48,  36 },
    { "adc hl,hl", 110, 111,  84 }, { "adc hl,sp",  57,  60,  52 },
    { "sbc hl,bc",  86,  82,  80 }, { "sbc hl,de",  86,  82,  80 },
    { "sbc hl,hl",  38,  40,  32 }, { "sbc hl,sp", 156, 152, 260 },
    { "ldi",       181, 180,  80 }, { "ldd",       181, 180,  80 },
    { "cpi",       164, 156, 408 }, { "cpd",       164, 156, 408 },
    { "rld",       201, 197, 164 }, { "rrd",       229, 224, 136 },
    { "neg",         9,   8,   8 },
    { "ld (nn),bc", 47,  46,  68 }, { "ld bc,(nn)", 47,  46,  68 },
    { "ld (nn),de", 47,  46,  68 }, { "ld de,(nn)", 47,  46,  68 },
    { "ld (nn),sp", 57,  58,   0 },
};

static int emulated_time(int cpu, const char *mnem, const char *rest)
{
    char a[64], b[64], sig[160];
    const char *p = copy_op(rest, a, sizeof(a));
    int i;

    copy_op(p, b, sizeof(b));
    if (classify(a, NULL) == OP_MEM_ABS) snprintf(a, sizeof(a), "(nn)");
    if (classify(b, NULL) == OP_MEM_ABS) snprintf(b, sizeof(b), "(nn)");
    snprintf(sig, sizeof(sig), "%s%s%s%s%s", mnem, a[0] ? " " : "", a, b[0] ? "," : "", b);
    for (i = 0; i < (int)(sizeof(emulated_tab) / sizeof(emulated_tab[0])); i++)
        if (!strcmp(emulated_tab[i].sig, sig)) {
            int t = cpu == TICKS_CPU_GBZ80 ? emulated_tab[i].gb :
                    cpu == TICKS_CPU_8085 ? emulated_tab[i].i8085 : emulated_tab[i].i8080;
            return t ? t : -1;
        }
    return -1;
}

static int ticks_808x(int cpu, const char *mnem, const char *rest,
                      int cond, int indirect, int backward, int *fallback)
{
    int taken = backward || !cond;
    int i8085 = (cpu == TICKS_CPU_8085);
    int ivm1 = (cpu == TICKS_CPU_VM1);
    char a[64], b[64];
    int ka, kb;
    int t = -1;
    const char *p;

    if (strcmp(mnem, "halt") == 0)
        return set_fb(fallback, i8085 ? 5 : 7);
    if ((strcmp(mnem, "jp") == 0) && indirect)
        return set_fb(fallback, i8085 ? 6 : 5);
    if (i8085) {
        t = ticks_8085_ext(mnem, rest, backward);
        if (t >= 0)
            return t;
    }
    if (ivm1) {
        t = ticks_vm1_ext(mnem, rest);
        if (t >= 0)
            goto rs;
    }
    t = emulated_time(cpu, mnem, rest);
    if (t >= 0)
        return t;
    if (strcmp(mnem, "call") == 0)
        t = cond ? pick(taken, i8085 ? 18 : 17, i8085 ? 9 : 11) : (i8085 ? 18 : 17);
    else if (strcmp(mnem, "rst") == 0)
        t = 12;
    else if (strcmp(mnem, "ret") == 0)
        t = cond ? pick(taken, i8085 ? 12 : 11, i8085 ? 6 : 5) : 10;
    else if (strcmp(mnem, "jp") == 0)
        t = cond ? pick(taken, 10, i8085 ? 7 : 10) : 10;
    else if (strcmp(mnem, "jr") == 0)       /* z80asm makes it a jp */
        t = cond ? pick(taken, 10, i8085 ? 7 : 10) : 10;
    else if (strcmp(mnem, "djnz") == 0)     /* dec b ; jp nz */
        t = (i8085 ? 4 : 5) + pick(taken, 10, i8085 ? 7 : 10);
    else if (strcmp(mnem, "push") == 0)
        t = i8085 ? 12 : 11;
    else if (strcmp(mnem, "pop") == 0)
        t = 10;
    else if (strcmp(mnem, "nop") == 0)
        t = 4;
    else if (strcmp(mnem, "ex") == 0)
        t = ticks_ex(cpu, rest);
    else if (strcmp(mnem, "in") == 0 || strcmp(mnem, "out") == 0)
        t = 10;
    else if (strcmp(mnem, "daa") == 0 || strcmp(mnem, "cpl") == 0 ||
             strcmp(mnem, "scf") == 0 || strcmp(mnem, "ccf") == 0 ||
             strcmp(mnem, "rlca") == 0 || strcmp(mnem, "rrca") == 0 ||
             strcmp(mnem, "rla") == 0 || strcmp(mnem, "rra") == 0 ||
             strcmp(mnem, "di") == 0 || strcmp(mnem, "ei") == 0)
        t = 4;
    else {
        p = copy_op(rest, a, sizeof(a));
        copy_op(p, b, sizeof(b));
        ka = classify(a, NULL);
        kb = classify(b, NULL);

        if (strcmp(mnem, "ld") == 0) {
            t = ticks_808x_ld(cpu, ka, kb, a, b);
            /* (hl+) / (hl-) are z80asm synthetics: the access plus inc/dec hl. */
            if (t >= 0 && ((ka == OP_MEM_HL && hl_postop(a)) || (kb == OP_MEM_HL && hl_postop(b))))
                t += i8085 ? 6 : 5;
        }
        else if (strcmp(mnem, "inc") == 0 || strcmp(mnem, "dec") == 0) {
            if (ka == OP_RP)
                t = i8085 ? 6 : 5;
            else if (ka == OP_MEM_HL)
                t = 10;
            else if (ka == OP_R8)
                t = i8085 ? 4 : 5;
        } else if (strcmp(mnem, "add") == 0 && ka == OP_RP)
            t = 10;
        else if (is_alu8(mnem)) {
            int k = (kb != OP_EMPTY) ? kb : ka;
            if (k == OP_MEM_HL)
                t = 7;
            else if (k == OP_IMM)
                t = 7;
            else if (k == OP_R8)
                t = 4;
        }
    }
rs:
    if (t >= 0 && ivm1 && vm1_has_rs(rest))
        t += 4;
    return t;
}

static int ticks_gbz80_ld(const char *mnem, int ka, int kb,
                          const char *a, const char *b)
{
    if (strcmp(mnem, "ldh") == 0) {
        if ((ka == OP_R8 && kb == OP_MEM_ABS) || (ka == OP_MEM_ABS && kb == OP_R8))
            return 12;
        if ((ka == OP_R8 && kb == OP_MEM_C) || (ka == OP_MEM_C && kb == OP_R8))
            return 8;
        return -1;
    }
    /* ld hl,sp+* is 12. classify() treats "sp+n" as OP_RP. */
    if (ident_eq(a, "hl") && plus_off_base(b, "sp"))
        return 12;
    if (ka == OP_RP && kb == OP_IMM)
        return 12;
    if (ka == OP_R8 && kb == OP_IMM)
        return 8;
    if (ka == OP_MEM_HL && kb == OP_IMM)
        return 12;
    if ((ka == OP_MEM_HL && kb == OP_R8) || (ka == OP_R8 && kb == OP_MEM_HL))
        return 8;
    if (ka == OP_R8 && kb == OP_R8)
        return 4;
    if ((ka == OP_R8 && kb == OP_MEM_RP) || (ka == OP_MEM_RP && kb == OP_R8))
        return 8;
    if ((ka == OP_R8 && kb == OP_MEM_C) || (ka == OP_MEM_C && kb == OP_R8))
        return 8;
    if (ka == OP_MEM_ABS && kb == OP_RP && ident_eq(b, "sp"))
        return 20;
    /* No native 16-bit absolute load or store: z80asm calls a helper. */
    if (ka == OP_RP && kb == OP_MEM_ABS && ident_eq(a, "hl"))
        return 68;
    if (ka == OP_MEM_ABS && kb == OP_RP && ident_eq(b, "hl"))
        return 67;
    if ((ka == OP_R8 && kb == OP_MEM_ABS) || (ka == OP_MEM_ABS && kb == OP_R8))
        return 16;
    if (ka == OP_RP && kb == OP_RP)
        return ticks_rp_copy(TICKS_CPU_GBZ80);
    {
        int t = ticks_ld_word(TICKS_CPU_GBZ80, ka, kb, a, b);
        if (t >= 0)
            return t;
    }
    return -1;
}

/* gbz80. No IX/IY. Halt, stop, and jp (hl) set *fallback. */
static int ticks_gbz80(const char *mnem, const char *rest,
                       int cond, int indirect, int backward, int *fallback)
{
    int taken = backward || !cond;
    char a[64], b[64];
    int ka, kb;
    const char *p;

    if (strcmp(mnem, "halt") == 0 || strcmp(mnem, "stop") == 0)
        return set_fb(fallback, 4);
    if ((strcmp(mnem, "jp") == 0) && indirect)
        return set_fb(fallback, 4);
    {
        int e = emulated_time(TICKS_CPU_GBZ80, mnem, rest);
        if (e >= 0)
            return e;
    }
    if (strcmp(mnem, "call") == 0)
        return cond ? pick(taken, 24, 12) : 24;
    if (strcmp(mnem, "rst") == 0)
        return 16;
    if (strcmp(mnem, "ret") == 0)
        return cond ? pick(taken, 20, 8) : 16;
    if (strcmp(mnem, "reti") == 0)
        return 16;
    if (strcmp(mnem, "jp") == 0)
        return cond ? pick(taken, 16, 12) : 16;
    if (strcmp(mnem, "jr") == 0)
        return cond ? pick(taken, 12, 8) : 12;
    /* djnz is not native (byte 10 is stop). z80asm expands to dec b / jr nz. */
    if (strcmp(mnem, "djnz") == 0)
        return pick(taken, 16, 12);
    if (strcmp(mnem, "push") == 0)
        return 16;
    if (strcmp(mnem, "pop") == 0)
        return 12;
    if (strcmp(mnem, "nop") == 0 || strcmp(mnem, "di") == 0 ||
        strcmp(mnem, "ei") == 0 || strcmp(mnem, "scf") == 0 ||
        strcmp(mnem, "ccf") == 0 || strcmp(mnem, "cpl") == 0 ||
        strcmp(mnem, "daa") == 0 || strcmp(mnem, "rlca") == 0 ||
        strcmp(mnem, "rrca") == 0 || strcmp(mnem, "rla") == 0 ||
        strcmp(mnem, "rra") == 0)
        return 4;
    if (strcmp(mnem, "ex") == 0)
        return ticks_ex(TICKS_CPU_GBZ80, rest);
    if (ticks_xfer_once(mnem))
        return 16;

    p = copy_op(rest, a, sizeof(a));
    copy_op(p, b, sizeof(b));
    ka = classify(a, NULL);
    kb = classify(b, NULL);

    if (strcmp(mnem, "ld") == 0 || strcmp(mnem, "ldh") == 0)
        return ticks_gbz80_ld(mnem, ka, kb, a, b);
    if (strcmp(mnem, "inc") == 0 || strcmp(mnem, "dec") == 0) {
        if (ka == OP_RP)
            return 8;
        if (ka == OP_MEM_HL)
            return 12;
        if (ka == OP_R8)
            return 4;
        return -1;
    }
    if (strcmp(mnem, "add") == 0 && ka == OP_RP && ident_eq(a, "sp"))
        return 16;
    if (strcmp(mnem, "add") == 0 && ka == OP_RP)
        return 8;
    if (is_alu8(mnem)) {
        int k = (kb != OP_EMPTY) ? kb : ka;
        if (k == OP_MEM_HL)
            return 8;
        if (k == OP_IMM)
            return 8;
        if (k == OP_R8)
            return 4;
        return -1;
    }
    if (strcmp(mnem, "swap") == 0)
        return (ka == OP_MEM_HL) ? 16 : 8;
    if (is_shift8(mnem)) {
        if (ka == OP_MEM_HL)
            return 16;
        if (ka == OP_RP)
            return ticks_rp_shift(TICKS_CPU_GBZ80, mnem, a);
        if (ka == OP_R8)
            return 8;
        return -1;
    }
    if (strcmp(mnem, "bit") == 0)
        return (kb == OP_MEM_HL) ? 12 : 8;
    if (strcmp(mnem, "res") == 0 || strcmp(mnem, "set") == 0)
        return (kb == OP_MEM_HL) ? 16 : 8;
    return -1;
}

/* Documented T-states from the mnemonic and operands. Return 0 and set
 * *fallback on halt, jp (hl)/(ix)/(iy), or an unknown form. */
int ticks_for_src(int cpu_kind, const char *src, int backward, int *fallback)
{
    char mnem[16];
    const char *rest;
    int cond = 0, indirect = 0;
    int t;

    if (fallback)
        *fallback = 0;

    rest = mnem_and_rest(src, mnem, sizeof(mnem));
    if (!mnem[0])
        return 0;

    parse_control(src, NULL, &cond, &indirect, NULL, 0, NULL, 0);

    if (cpu_kind == TICKS_CPU_8080 || cpu_kind == TICKS_CPU_8085 ||
        cpu_kind == TICKS_CPU_VM1)
        t = ticks_808x(cpu_kind, mnem, rest, cond, indirect, backward, fallback);
    else if (cpu_kind == TICKS_CPU_GBZ80)
        t = ticks_gbz80(mnem, rest, cond, indirect, backward, fallback);
    else
        t = ticks_z80ish(cpu_kind, mnem, rest, cond, indirect, backward, fallback);

    if (t < 0) {
        if (fallback)
            *fallback = 1;
        return 0;
    }
    return t;
}
