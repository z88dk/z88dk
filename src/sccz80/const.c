/*
 *      Small C+ Compiler
 *      Split into parts 3/3/99 djm
 *
 *      This part deals with the evaluation of a constant
 */

#include "ccdefs.h"

#include <limits.h>
#include <math.h>
#include "utlist.h"

static Type *get_member(Type *tag);
static unsigned long read_ucn(void);
static int utf8_bytes(unsigned long cp, unsigned char *dst);
static int peek_ucn(void);


typedef struct elem_s {
    struct elem_s *next;
    Kind           kind;
    int            written;
    int            litlab;
    zdouble        value;
    unsigned char  fa[MAX_MANTISSA_SIZE + 1];      /* The parsed representation */
    char           str[60];    /* A raw string version */
} elem_t;

struct fp_decomposed {
    int       exponent;
    uint8_t   sign;
    uint8_t   mantissa[MAX_MANTISSA_SIZE + 1];
};

static elem_t    *bigconst_queue = NULL;


static int  hex(char c);
static int  hex_float_span(char *s, char **end);
static int  pstr(LVALUE *lval);
static int  tstr(int32_t *val);
static int  wide_unit(void);
static int  wide_string_bytes(void);

/* Width of the last string literal. A wide string is 16-bit units. */
static int lit_elem = 1;
static int wide_lit_expr = 0;
static int wide_ptr_cast_expr = 0;

int literal_elem_size(void)
{
    return lit_elem;
}

void wide_lit_expr_reset(void)
{
    wide_lit_expr = 0;
    wide_ptr_cast_expr = 0;
}

int wide_lit_expr_seen(void)
{
    return wide_lit_expr;
}

void wide_ptr_cast_expr_set(int seen)
{
    wide_ptr_cast_expr = seen ? 1 : 0;
}

int wide_ptr_cast_expr_seen(void)
{
    return wide_ptr_cast_expr;
}
static int  fnumber(LVALUE *val);
static int  number(LVALUE *lval);

/* Unary minus is parsed outside number(). An odd depth means this
   magnitude will be negated an odd number of times. */
static int unary_minus_depth;

void set_unary_minus(int on)
{
    if (on)
        unary_minus_depth++;
    else if (unary_minus_depth)
        unary_minus_depth--;
}

static void dofloat_ieee(double raw, unsigned char fa[]);
static void dofloat_ieee16(double raw, unsigned char fa[]);
static void dofloat_z80(double raw, unsigned char fa[]);
static void dofloat_mbfs(double raw, unsigned char fa[]);
static void dofloat_mbf40(double raw, unsigned char fa[]);
static void dofloat_mbf64(double raw, unsigned char fa[]);
static void dofloat_am9511(double raw, unsigned char fa[]);
static void decompose_float(double raw, struct fp_decomposed *fs);


/* Modified slightly to sort have two pools - one for strings and one
 * for doubles..
 */

int constant(LVALUE* lval)
{
    int32_t val;
    lval->val_type = KIND_INT;
    lval->ltype = type_int;
    lval->is_const = 1; /* assume constant will be found */
    lval->wide_lit = 0;
    lval->wide_conv = 0;
    lval->wide_elem = 0;
    if (fnumber(lval)) {
        load_constant(lval);
        lval->flags = FLAGS_NONE;
        return (1);
    } else if (number(lval) || pstr(lval)) {
        if (lval->val_type == KIND_LONG)
            vlongconst(lval->const_val);
        else
            vconst(lval->const_val);
        return (1);
    } else if (tstr(&val)) {
        lval->const_val = val;
        lval->is_const = 0; /* string address not constant */
        /* wchar_t is a 16-bit int, so a wide string decays to int *. */
        if (lit_elem == 2) {
            lval->ltype = make_pointer(type_int);
            lval->ptr_type = KIND_INT;
            lval->wide_lit = 1;
        } else {
            lval->ltype = make_pointer(c_default_unsigned ? type_uchar : type_char);
            lval->ptr_type = KIND_CHAR;
        }
        lval->val_type = KIND_INT;
        lval->flags = FLAGS_NONE;
        immedlit(litlab,lval->const_val);
        nl();
        return (1);
    } 
    lval->is_const = 0;
    return (0);
}

/* C99 hexadecimal floating constant: 0x1.8p3, 0x1p3, 0x.8p4.
   The p exponent is required, and so is one hex digit.
   Without that exponent, number() keeps 0x10 as an integer.
   strtod fills const_val. The target bytes come from the hex
   digits, because a host double cannot carry an MBF64 significand
   and decompose_float drops a carry at a binade boundary. */
static int hex_float_span(char *s, char **end)
{
    char *t;
    int digits;

    if (s[0] != '0' || (s[1] != 'x' && s[1] != 'X'))
        return 0;
    t = s + 2;
    digits = 0;
    while (hex(*t)) {
        digits++;
        t++;
    }
    if (*t == '.') {
        t++;
        while (hex(*t)) {
            digits++;
            t++;
        }
    }
    if (digits == 0)
        return 0;
    if (*t != 'p' && *t != 'P')
        return 0;
    t++;
    if (*t == '+' || *t == '-')
        t++;
    if (!numeric(*t))
        return 0;
    while (numeric(*t))
        t++;
    *end = t;
    return 1;
}

/* One hex digit into an integer significand. Bits that fall off
   the top of the 64-bit window are kept only as a sticky flag.
   Rounding looks at the guard bit, so the sticky flag is unused. */
static void hex_push(uint64_t *sig, int *nbits, int dig)
{
    if (*nbits <= 60) {
        *sig = (*sig << 4) | (unsigned)dig;
        *nbits += 4;
        return;
    }
    if (*nbits < 64) {
        int room = 64 - *nbits;

        *sig = (*sig << room) | ((unsigned)dig >> (4 - room));
        *nbits = 64;
        return;
    }
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

/* s points at the 0x. sign is the leading + or - count, not a
   unary operator applied later. The stored exponent is the power
   of a significand in [0.5, 1): 1.0 has exponent 1. */
static void parse_hex_exact(char *s, int sign, LVALUE *lval)
{
    uint64_t sig = 0;
    long long bexp = 0;
    long long k_lsb;
    long long E;
    int nbits = 0;
    int point = 0;
    int frac = 0;
    int sig_digits = 0;
    int seen = 0;
    int exp_sign = 1;
    int m = 0;
    int dig;

    s += 2;
    while (*s == '.' || hex_digit(*s) >= 0) {
        if (*s == '.') {
            point = 1;
            s++;
            continue;
        }
        dig = hex_digit(*s);
        s++;
        if (!seen) {
            if (dig == 0) {
                if (point)
                    frac++;
                continue;
            }
            seen = 1;
        }
        hex_push(&sig, &nbits, dig);
        sig_digits++;
        if (point)
            frac++;
    }
    if (*s == 'p' || *s == 'P')
        s++;
    if (*s == '+')
        s++;
    else if (*s == '-') {
        exp_sign = -1;
        s++;
    }
    while (*s >= '0' && *s <= '9') {
        int d = *s - '0';

        if (bexp > (1000000000LL - d) / 10)
            bexp = 1000000000LL;
        else
            bexp = bexp * 10 + d;
        s++;
    }
    if (exp_sign < 0)
        bexp = -bexp;

    lval->hex_valid = 1;
    lval->hex_sign = (unsigned char)(sign ? 1 : 0);
    lval->hex_sig = 0;
    lval->hex_exp = 0;
    if (!seen || sig == 0)
        return;

    k_lsb = bexp - 4LL * frac + (4LL * sig_digits - nbits);
    while (m < 63 && (sig >> (m + 1)) != 0)
        m++;
    E = k_lsb + m + 1;
    if (m < 63)
        sig <<= (63 - m);
    if (E > 1000000)
        E = 1000000;
    else if (E < -1000000)
        E = -1000000;
    lval->hex_sig = sig;
    lval->hex_exp = (int)E;
}

int fnumber(LVALUE *lval)
{
    int i,k; /* flag and mask */
    int minuses;
    int hexlit;
    char* start; /* copy of pointer to starting point */
    char* s; /* points into source code */
    char* end;
    char* span;
    double dval;

    start = s = line + lptr; /* save starting point */
    k = 1;
    minuses = 0;
    hexlit = 0;
    while (k) {
        k = 0;
        if (*s == '+') {
            ++s;
            k = 1;
        }
        if (*s == '-') {
            ++s;
            minuses++;
            k = 1;
        }
    }

    while (*s == ' ') /* Ignore white space after sign */
        s++;

    if (hex_float_span(s, &span)) {
        dval = strtod(start, &end);
        if (end < span)
            return 0;
        hexlit = 1;
    } else {
        while (numeric(*s))
            ++s;

        /* An exponent may be written with a capital E, as in 1E5. */
        if (*s != '.' && *s != 'e' && *s != 'E' && *s != 'f') {
            s++;
            return 0;
        }
        s++;
        if ( *s == '+' || *s == '-')
            ++s;
        while (numeric(*s))
            ++s;

        lptr = (s--) - line; /* save ending point */
        dval = strtod(start, &end);
        if (end == start)
            return 0;
    }

    lptr = end - line;

    lval->val_type = KIND_DOUBLE;
    lval->ltype = type_double;

    do {
        int isunsigned = 0;
        int islong = 0;

        /* number() folds suffix case. A dotted constant stops in this
           loop, so 1.5F and 1.0L have to be accepted here. */
        if ( line[lptr] == 'f' || line[lptr] == 'F' ) {
            lptr++;
            if ( line[lptr] == '1' && line[lptr+1] == '6') {
                lptr+=2;
                lval->val_type = KIND_FLOAT16;
                lval->ltype = type_float16;
            }
            break;
        } 
        
        if ( line[lptr] == 'u' ) {
            isunsigned = 1;
        }

        if ( line[lptr] == 'l' || line[lptr] == 'L') {
            lptr++;
            islong = 1;
        } else if ( line[lptr] == 'h' ) {
            lptr++;
        }

        if ( line[lptr] == 'k') {
            lptr++;
            if ( islong ) {
                lval->val_type = KIND_ACCUM32;
                lval->ltype = isunsigned ? type_uaccum32 : type_accum32;
            } else {
                lval->val_type = KIND_ACCUM16;
                lval->ltype = isunsigned ? type_uaccum16 : type_accum16;
            }
        }
    } while ( 0);


    for ( i = 0; i < buffer_fps_num; i++ ) 
        fprintf(buffer_fps[i], "%.*s", (int)(line+lptr-start), start);

    lval->const_val = dval;
    if (hexlit)
        parse_hex_exact(s, minuses & 1, lval);

    return (1); /* report success */
}


/* Digit into an unsigned magnitude. Signed overflow here is undefined,
   and the hosts that build sccz80 at -O2 do not wrap it. */
static void accumulate_digit(uint64_t *mag, int *overflow, unsigned base, unsigned digit)
{
    if (*overflow || *mag > (UINT64_MAX - digit) / base)
        *overflow = 1;
    *mag = *mag * base + digit;
}

int number(LVALUE *lval)
{
    char c;
    int minus;
    int again;
    uint64_t mag;
    uint64_t bits;
    int64_t sk;
    int overflow = 0;
    int isunsigned = 0;
    int explicit_suffix = 0;
    int base = 10;

    mag = 0;
    again = minus = 1;
    while (again) {
        again = 0;
        if (cmatch('+'))
            again = 1;
        if (cmatch('-')) {
            minus = (-minus);
            again = 1;
        }
    }
    if (ch() == '0' && toupper(nch()) == 'X') {
        /* 0xg and a bare 0x are not hex constants. Leave the prefix
           where it is. Eating it made junk() skip only the tail, and
           the parser then reported the leading 0 a second time. */
        if (!hex(line[lptr + 2]))
            return (0);
        base = 16;
        gch();
        gch();
        while (hex(ch())) {
            c = inbyte();
            if (c <= '9')
                accumulate_digit(&mag, &overflow, 16, c - '0');
            else
                accumulate_digit(&mag, &overflow, 16, (c & 95) - '7');
        }
        goto typecheck;
    }
    if (ch() == '0' && toupper(nch()) == 'B') {
        base = 2;
        gch();
        gch();
        if (ch() != '0' && ch() != '1')
            return (0);
        while (ch() == '0' || ch() == '1') {
            c = inbyte();
            accumulate_digit(&mag, &overflow, 2, c - '0');
        }
        goto typecheck;
    }
    if (ch() == '0') {
        char *p = line + lptr + 1;
        int bad = 0;

        /* 089 is not octal. Skipping 8 and 9 used to leave zero. */
        while (numeric(*p)) {
            if (*p >= '8')
                bad = 1;
            p++;
        }
        if (bad) {
            warningfmt("invalid-value","Invalid digit in octal constant");
            base = 10;
            while (numeric(ch())) {
                c = inbyte();
                accumulate_digit(&mag, &overflow, 10, c - '0');
            }
        } else {
            base = 8;
            gch();
            while (numeric(ch())) {
                c = inbyte();
                accumulate_digit(&mag, &overflow, 8, c - '0');
            }
        }
        goto typecheck;
    }
    if (numeric(ch()) == 0)
        return (0);
    while (numeric(ch())) {
        c = inbyte();
        accumulate_digit(&mag, &overflow, 10, c - '0');
    }
typecheck:
    /* Apply a leading sign consistently to every integer base.  The
       hexadecimal, binary and octal paths used to consume '-' but leave the
       magnitude positive, turning e.g. -0x12345678L into an unsigned bit
       pattern. Negate in unsigned so the signed minimum is defined. */
    bits = (minus < 0) ? (uint64_t)(0 - mag) : mag;
    if (!overflow && mag <= (uint64_t)INT64_MAX)
        sk = (minus < 0) ? -(int64_t)mag : (int64_t)mag;
    else if (!overflow && minus < 0 && mag == (UINT64_C(1) << 63))
        sk = INT64_MIN;
    else
        sk = (int64_t)bits;
    lval->const_val = sk;
    lval->int_const_val = bits;
    lval->int_const_valid = 1;
    lval->val_type = KIND_CHAR;
    /* Keep type selection independent of zdouble.  The latter may have only
       53 bits of precision on the build host, while the magnitude is exact. */
    if ( sk >= 256 || sk < -127 ) {
        lval->val_type = KIND_INT;
    }
    if ( sk >= 65536 || sk < -32767 ) {
        lval->val_type = KIND_LONG;
    }
    if ( overflow || mag > UINT32_MAX || (uint64_t)sk > UINT32_MAX || sk < INT32_MIN ) {
        lval->val_type = KIND_LONGLONG;
    }

    /* C integer constants written in a non-decimal base may use the
       unsigned type of their size class when they do not fit its signed
       range.  Keep the decision based on the exact integer parse: const_val
       is a zdouble and cannot safely represent every 32/64-bit value on
       hosts where long double is only double.  The explicit sign path stays
       signed, matching the legacy treatment of -0x... literals. */
    if (!isunsigned && base != 10 && minus >= 0
        && lval->val_type != KIND_LONGLONG) {
        int64_t smax = lval->val_type == KIND_INT ? 32767 : INT32_MAX;
        if (sk > smax)
            isunsigned = 1;
    }
    lval->is_const = 1;

    while (checkws() == 0 ) {
        int loop = 0;

        if (cmatch('L')) {
            explicit_suffix = 1;
            lval->val_type = KIND_LONG;
            if (cmatch('L'))
                lval->val_type = KIND_LONGLONG;
            /* 1LU and 1LLU, as well as 1UL and 1ULL. */
            if (cmatch('U') || cmatch('u')) {
                isunsigned = 1;
                lval->const_val = (zdouble)bits;
            }
            break;
        }
        if (cmatch('U') || cmatch('u')) {
            explicit_suffix = 1;
            isunsigned = 1;
            lval->const_val = (zdouble)bits;
            loop = 1;
        } else if (cmatch('S')) {
            explicit_suffix = 1;
            isunsigned = 0;
            loop = 1;
        } else if (amatch("f16")) {
            lval->val_type = KIND_FLOAT16;
            lval->ltype = type_float16;
            break;
        } else if (cmatch('f')) {
            lval->val_type = KIND_DOUBLE;
            lval->ltype = type_double;
            break;
        }

        if ( amatch("hk") || amatch("k")) {
            lval->val_type = KIND_ACCUM16;
            lval->ltype = isunsigned ? type_uaccum16 : type_accum16;
            break;
        } else if ( amatch("lk")) {
            lval->val_type = KIND_ACCUM32;
            lval->ltype = isunsigned ? type_uaccum32 : type_accum32;
            break;
        }
        if (!loop) break;
    }
    /* An unsuffixed non-decimal that does not fit in signed long long
       uses unsigned long long. An L or LL suffix keeps the signed type,
       so 0x8000000000000000LL stays the signed minimum bit pattern.
       Decimal does not promote. */
    if (!explicit_suffix && !overflow && base != 10 && minus >= 0
        && lval->val_type == KIND_LONGLONG && !isunsigned
        && mag > (uint64_t)INT64_MAX)
        isunsigned = 1;
    /* An unsuffixed decimal outside signed int is long. `32768U` still
       fits in unsigned int, and `0x8000` is unsigned int. */
    if (base == 10 && !isunsigned && lval->val_type == KIND_INT && sk > 32767)
        lval->val_type = KIND_LONG;
    if ( lval->val_type == KIND_LONGLONG ) {
        if ( isunsigned )
            lval->ltype = type_ulonglong;
        else
            lval->ltype = type_longlong;
    } else if ( lval->val_type == KIND_LONG ) {
        if ( isunsigned )
            lval->ltype = type_ulong;
        else
            lval->ltype = type_long;
    } else {
        if ( isunsigned ) 
            lval->ltype = type_uint;
        else
            lval->ltype = type_int;
    }
    /* A suffix can force a type that does not hold this value.
       2147483648L is not a signed long. Warn before the wrap.
       Unary minus is applied after this returns. An odd count of
       those minuses turns the magnitude 2^(n-1) into the signed
       minimum, which does fit. */
    if (lval->ltype && kind_is_integer(lval->ltype->kind)) {
        unsigned width = lval->ltype->size > 0 ? (unsigned)lval->ltype->size * 8 : 64;
        int out = 0;

        /* A uint64 of all-ones is -1U, which does fit a narrower unsigned
           type. Only a positive magnitude that does not fit warns. */
        if (overflow)
            out = 1;
        else if (width < 64 && lval->ltype->isunsigned) {
            if (sk > 0 && (uint64_t)sk >= (UINT64_C(1) << width))
                out = 1;
        } else if (width < 64) {
            int64_t max = (int64_t)((UINT64_C(1) << (width - 1)) - 1);
            int64_t min = -(int64_t)(UINT64_C(1) << (width - 1));
            int64_t magnitude = (int64_t)(UINT64_C(1) << (width - 1));
            int64_t range = sk;

            if (range == magnitude && (unary_minus_depth & 1))
                range = min;
            if (range > max || range < min)
                out = 1;
        } else if (!lval->ltype->isunsigned && base == 10) {
            /* Exactly one minus, here or in heir1, is the signed minimum.
               Both is a double negation and does not fit. Hex keeps the
               low 64 bits without a warning: 0x8000000000000000LL is the
               signed minimum bit pattern already. */
            uint64_t lim = UINT64_C(1) << 63;
            int is_min = ((minus < 0) ? 1 : 0) ^ (unary_minus_depth & 1);

            if (mag > lim || (mag == lim && !is_min))
                out = 1;
        }
        if (out)
            warningfmt("limited-range", "Integer constant is out of range");
    }
    NormaliseIntegerConstant(lval);
    return (1);
}

/* The short shift-xor skips a span number() would have read. Parse
   this one token the same way, then put the line back. A ')' on the
   terminating NUL stops the suffix scan from reading the next line,
   which this caller still has to parse. A suspended source echo
   swallows diagnostics; the take does not run in that copy. */
void diagnose_integer_token(int extra_minus)
{
    LVALUE lval;
    int saved_lptr;
    int n;
    int i;
    char saved0;
    char saved1;

    if (buffer_fps_num)
        return;
    if (extra_minus < 0)
        extra_minus = 0;
    memset(&lval, 0, sizeof(lval));
    saved_lptr = lptr;
    n = 0;
    while (n < LINESIZE - 1 && line[n] != 0)
        n++;
    saved0 = 0;
    saved1 = 0;
    if (n < LINESIZE - 1) {
        saved0 = line[n];
        saved1 = line[n + 1];
        line[n] = ')';
        line[n + 1] = 0;
    }
    for (i = 0; i < extra_minus; i++)
        set_unary_minus(1);
    number(&lval);
    for (i = 0; i < extra_minus; i++)
        set_unary_minus(0);
    if (n < LINESIZE - 1) {
        line[n] = saved0;
        line[n + 1] = saved1;
    }
    lptr = saved_lptr;
}

int hex(char c)
{
    char c1;

    c1 = toupper(c);
    return ((c1 >= '0' && c1 <= '9') || (c1 >= 'A' && c1 <= 'F'));
}


static void raw_string_eol(void);

/* One code unit of a wide literal. A simple escape is the same byte
   as a narrow literal. An octal escape is at most three digits and
   keeps the 16-bit value (narrow litchar keeps the low 8 bits).
   Hex consumes every following digit. A universal character name is
   the code point, not UTF-8. The value has to fit in 16 bits. */
static int wide_unit(void)
{
    if (ch() == '\\' && nch() >= '0' && nch() <= '7') {
        int i = 3;
        int oct = 0;

        gch();
        while (i-- > 0 && ch() >= '0' && ch() <= '7')
            oct = (oct << 3) + gch() - '0';
        return oct;
    }
    if (ch() == '\\' && nch() != 0 &&
        (nch() == 'x' || nch() == 'u' || nch() == 'U')) {
        gch();
        if (ch() == 'u' || ch() == 'U') {
            unsigned long cp = read_ucn();

            if (cp > 0xFFFFUL)
                errorfmt("universal character name does not fit a wide character", 1);
            return (int)(cp & 0xFFFFUL);
        }
        gch();
        {
            unsigned long v = 0;
            int digits = 0;
            int ovf = 0;

            while (hex(ch())) {
                int d = ch();

                gch();
                d = (d <= '9') ? (d - '0') : ((d & 95) - '7');
                if (v > (ULONG_MAX >> 4))
                    ovf = 1;
                else
                    v = (v << 4) + (unsigned)d;
                if (v > 0xFFFFUL)
                    ovf = 1;
                digits++;
            }
            if (digits == 0)
                warningfmt("parser", "Hex escape sequence out of range");
            if (ovf)
                errorfmt("hex escape does not fit a wide character", 1);
            return (int)(v & 0xFFFFUL);
        }
    }
    return (unsigned char)litchar();
}

int pstr(LVALUE *lval)
{
    int k;
    int wide = 0;

    lval->val_type = KIND_INT;
    if ( c_default_unsigned ) {
        lval->ltype = type_uint;
    } else {
        lval->ltype = type_int;
    }
    /* The L of a wide character is not an identifier. */
    if (ch() == 'L' && nch() == '\'') {
        wide = 1;
        gch();
        /* wchar_t is a 16-bit int, including when char is unsigned. */
        lval->ltype = type_int;
    }
    if (cmatch('\'')) {
        k = 0;
        while (ch() != '\'') {
            if (ch() == 0) {
                raw_string_eol();
                break;
            }
            /* A multi-character wide constant keeps the last unit. */
            if (wide)
                k = wide_unit();
            else
                k = (k & 255) * 256 + litchar();
        }
        gch();
        lval->const_val = k;
        return (1);
    }
    return (0);
}

/* Scan in literals within function into temporary buffer and then
 * check to see if present elsewhere, if so do the merge as for doubles
 */

static void raw_string_eol(void)
{
    if (c_c1mode && ch() == 0) {
        fprintf(stderr, "Unterminated string\n");
        ccabort();
    }
}

int tstr(int32_t* val)
{
    int k = 0;
    int wide = 0;

    blanks();
    if (ch() == 'L' && nch() == '"') {
        wide = 1;
        gch();
    }
    if (cmatch('"') == 0)
        return (0);
    if (wide)
        wide_lit_expr = 1;
    lit_elem = wide ? 2 : 1;
    /* for(;;), not do-while: a wide continuation has already consumed
       the next opening quote, and do-while continue would test cmatch('"')
       against the first unit of that piece. */
    for (;;) {
        while (ch() != '"') {
            if (ch() == 0) {
                raw_string_eol();
                break;
            }
            if (wide) {
                int u = wide_unit();

                /* Room for this unit and the terminating wchar_t 0. */
                if (k + 4 >= LITABSZ) {
                    host_fatal("Literal Queue Overflow", 1);
                }
                tempq[k++] = (unsigned char)u;
                tempq[k++] = (unsigned char)(u >> 8);
                continue;
            }
            /* A universal character name is its UTF-8 bytes, not one mangled byte. */
            if (peek_ucn()) {
                unsigned char ub[4];
                int n, bi;

                gch();
                n = utf8_bytes(read_ucn(), ub);
                if (k + n >= LITABSZ - 1) {
                    host_fatal("Literal Queue Overflow", 1);
                }
                for (bi = 0; bi < n; bi++)
                    tempq[k++] = ub[bi];
                continue;
            }
            /* Room for this byte and the terminating NUL. */
            if (k >= LITABSZ - 1) {
                host_fatal("Literal Queue Overflow", 1);
            }
            tempq[k] = litchar();
            k++; /* counter */
        }
        gch();
        if (wide) {
            blanks();
            if (ch() == 'L' && nch() == '"') {
                gch();
                if (cmatch('"') == 0)
                    break;
                continue;
            }
            if (ch() == '"')
                errorfmt("Cannot concatenate a wide string with a string", 1);
            break;
        }
        if (cmatch('"') == 0)
            break;
    }
    if (wide == 0) {
        blanks();
        if (ch() == 'L' && nch() == '"')
            errorfmt("Cannot concatenate a string with a wide string", 1);
    }
    if (wide) {
        tempq[k++] = 0;
        tempq[k++] = 0;
    } else {
        tempq[k] = 0;
        k++;
    }
    return (storeq(k, tempq, val));
}

/*
 * Messed around with 5/5/99 djm to allow queues to start from 1
 * internally, but to the asm file show it to start from 0
 */

int storeq(int length, unsigned char* queue, int32_t* val)
{
    int j, k, len;
    /* Have stashed it in our temporary queue, we know the length, so lets
    * get checking to see if one exactly the same has already been placed
    * in there...
    */
    k = length;
    len = litptr - k; /* Amount of leeway to search through.. */
    j = 1; /* Literal queue starts from 1 not 0 now
                         * this allows scan for miniprintf to work
                         * correctly
                         */
    while (len >= j) {
        /* memcmp, not strncmp: a wide literal holds interior NUL bytes. */
        if (memcmp(queue, litq + j, k) == 0) {
            *val = j - 1;
            return (1);
        } /*success!*/
        j++;
    }
    /* If we get here, then dump it in the queue as per normal... */
    *val = (int32_t)litptr - 1;
    for (j = 0; j < k; j++) {
        /* Have to dump it in our special queue here for function literals */
        if ((litptr + 1) >= FNMAX) {
            host_fatal("Literal Queue Overflow", 1);
        }
        *(litq + litptr) = *(queue + j);
        litptr++;
    }
    return (k);
}

int qstr(double *val)
{
    int cnt = 0;
    int wide = 0;

    blanks();
    if (ch() == 'L' && nch() == '"') {
        wide = 1;
        gch();
    }
    if (cmatch('"') == 0)
        return (-1);

    lit_elem = wide ? 2 : 1;
    *val = gltptr;
    if (wide) {
        for (;;) {
            while (ch() != '"') {
                if (ch() == 0) {
                    raw_string_eol();
                    break;
                }
                cnt++;
                stowlit(wide_unit(), 2);
            }
            gch();
            blanks();
            if (ch() == 'L' && nch() == '"') {
                gch();
                if (cmatch('"') == 0)
                    break;
                continue;
            }
            if (ch() == '"')
                errorfmt("Cannot concatenate a wide string with a string", 1);
            break;
        }
        stowlit(0, 2);
        return (cnt);
    }
    do {
        while (ch() != '"') {
            if (ch() == 0) {
                raw_string_eol();
                break;
            }
            if (peek_ucn()) {
                unsigned char ub[4];
                int n, bi;

                gch();
                n = utf8_bytes(read_ucn(), ub);
                cnt += n;
                for (bi = 0; bi < n; bi++)
                    stowlit(ub[bi], 1);
                continue;
            }
            cnt++;
            stowlit(litchar(), 1);
        }
        gch();
    } while (cmatch('"') || (cmatch('\\') && cmatch('"')));

    blanks();
    if (ch() == 'L' && nch() == '"')
        errorfmt("Cannot concatenate a string with a wide string", 1);

    if (gltptr >= LITABSZ) {
        host_fatal("Literal Queue Overflow", 1);
    }
    glbq[gltptr++] = 0;
    return (cnt);
}

/* store integer i of size size bytes in global var literal queue */
void stowlit(int value, int size)
{
    if ((gltptr + size) >= LITMAX) {
        host_fatal("Literal Queue Overflow", 1);
    }
    putint(value, glbq + gltptr, size);
    gltptr += size;
}

/* \u / \U at the current character. Four or eight hex digits, not a surrogate. */
static unsigned long read_ucn(void)
{
    int kind = ch();
    int n = (kind == 'U') ? 8 : 4;
    unsigned long v = 0;
    int i;

    gch();
    for (i = 0; i < n; i++) {
        int d = ch();

        if (!hex(d))
            errorfmt("incomplete universal character name", 1);
        gch();
        v = (v << 4) + ((d <= '9') ? (d - '0') : ((d & 95) - '7'));
    }
    if (v > 0x10FFFFUL || (v >= 0xD800UL && v <= 0xDFFFUL))
        errorfmt("invalid universal character name", 1);
    return v;
}

/* UTF-8 bytes of a code point. A string stores these; a character constant does not. */
static int utf8_bytes(unsigned long cp, unsigned char *dst)
{
    if (cp < 0x80UL) {
        dst[0] = (unsigned char)cp;
        return 1;
    }
    if (cp < 0x800UL) {
        dst[0] = (unsigned char)(0xC0 | (cp >> 6));
        dst[1] = (unsigned char)(0x80 | (cp & 0x3FUL));
        return 2;
    }
    if (cp < 0x10000UL) {
        dst[0] = (unsigned char)(0xE0 | (cp >> 12));
        dst[1] = (unsigned char)(0x80 | ((cp >> 6) & 0x3FUL));
        dst[2] = (unsigned char)(0x80 | (cp & 0x3FUL));
        return 3;
    }
    dst[0] = (unsigned char)(0xF0 | (cp >> 18));
    dst[1] = (unsigned char)(0x80 | ((cp >> 12) & 0x3FUL));
    dst[2] = (unsigned char)(0x80 | ((cp >> 6) & 0x3FUL));
    dst[3] = (unsigned char)(0x80 | (cp & 0x3FUL));
    return 4;
}

static int peek_ucn(void)
{
    return ch() == '\\' && (nch() == 'u' || nch() == 'U');
}

/* Return current literal char & bump lptr */
unsigned char litchar(void)
{
    int i, oct;

    if (ch() != '\\')
        return (gch());
    if (nch() == 0)
        return (gch());
    gch();
    if (ch() == 'u' || ch() == 'U') {
        unsigned long cp = read_ucn();

        /* A character constant is one byte. A non-ASCII name is not truncated. */
        if (cp > 0x7FUL)
            errorfmt("universal character name does not fit a character constant", 1);
        return (unsigned char)cp;
    }
    switch (ch()) {
    case 'a': /* Bell */
        gch();
        return 7;
    case 'b': /* BS */
        gch();
        return 8;
    case 't': /* HT */
        gch();
        return 9;
    case 'r': /* default LF (10); -standard-escape-chars selects CR */
        gch();
        return c_standard_escapecodes ? 13 : 10;
    case 'v': /* VT */
        gch();
        return 11;
    case 'f': /* FF */
        gch();
        return 12;
    case 'n': /* default CR (13); -standard-escape-chars selects LF */
        gch();
        return c_standard_escapecodes ? 10 : 13;
    case '\"': /* " */
        gch();
        return 34;
    case '\'': /* ' */
        gch();
        return 39;
    case '\\': /* / */
        gch();
        return '\\';
    case '\?': /* ? */
        gch();
        return '\?';
    case 'l': /* LF (non standard)*/
        gch();
        return 10;
    case 'e':
        gch();
        return 27;
    }

    if (ch() != 'x' && (ch() < '0' || ch() > '7')) {
        warningfmt("parser","Unknown escape sequence \\%c", ch());
        return (gch());
    }
    if (ch() == 'x') {
        gch();
        oct = 0;
        i = 2;
        while (i-- > 0 && hex(ch())) {
            if (ch() <= '9')
                oct = (oct << 4) + (gch() - '0');
            else
                oct = (oct << 4) + ((gch() & 95) - '7');
        }
        if (isxdigit(ch())) {
            warningfmt("parser","Hex escape sequence out of range");
        }
        return ((char)oct);
    }

    i = 3;
    oct = 0;
    while (i-- > 0 && ch() >= '0' && ch() <= '7')
        oct = (oct << 3) + gch() - '0';
    if (i == 2)
        return (gch());
    else {
        return ((char)oct);
    }
}

/* Perform an offsetof(structure, member) */
void offset_of(LVALUE *lval)
{
    char   struct_name[NAMESIZE];
    char   memb_name[NAMESIZE];
    char   foundit = 0;

    memb_name[0] = struct_name[0] = 0;
    needchar('(');
    swallow("struct");
    if ( symname(struct_name) ) {
        needchar(',');
        if ( symname(memb_name) ) {
            Type* tag = find_tag(struct_name);

            /* Consider typedefs */
            if ( tag == NULL ) {
                SYMBOL *ptr;
                
                if (((ptr = findloc(struct_name)) != NULL) || ((ptr = findstc(struct_name)) != NULL) || ((ptr = findglb(struct_name)) != NULL)) {
                    if ( ispointer(ptr->ctype) && ptr->ctype->ptr->kind == KIND_STRUCT ) {
                        tag = ptr->ctype->ptr->tag;
                    } else if ( ptr->ctype->kind == KIND_STRUCT ) {
                        tag = ptr->ctype->tag;
                    } else {
//                        printf("%d\n",ptr->type);
                    }
                }
            }
            if ( tag != NULL ) {
                int bias = 0;
                Type *member = find_tag_field(tag, memb_name, &bias);

                if ( member != NULL ) {
                    foundit = 1;
                    lval->const_val = member->offset + bias;
                }
            }
        }
    }
    needchar(')');
    if ( foundit ) {
        lval->is_const = 1;
        lval->ltype = type_int;
        lval->val_type = KIND_INT;
        vconst(lval->const_val);
    } else {
        errorfmt("Cannot evaluate __builtin_offsetof(%s,%s)", 1, strlen(struct_name) ? struct_name : "<unknown>", strlen(memb_name) ? memb_name : "<unknown>");
    }


}

/* A type word, or a typedef, is not an expression operand. */
static int sizeof_type_word(const char *sname)
{
    static const char *words[] = {
        "const", "volatile", "register", "auto", "signed", "unsigned",
        "char", "int", "short", "long", "float", "double", "void",
        "enum", "struct", "union", "far", "near", "__sfr", "__banked",
        "_Bool", "_Float16", "_Accum", "typeof", "__typeof__",
        NULL
    };
    const char **w;
    SYMBOL *sym;

    for (w = words; *w != NULL; w++) {
        if (strcmp(sname, *w) == 0)
            return 1;
    }
    for (sym = locptr - 1; sym >= STARTLOC; sym--) {
        if (sym->storage == TYPDEF && strcmp(sym->name, sname) == 0)
            return 1;
    }
    for (sym = symtab; sym != NULL; sym = sym->hh.next) {
        if (sym->storage == TYPDEF && strcmp(sym->name, sname) == 0)
            return 1;
    }
    return 0;
}

/* 1 when the operand is an expression whose code must be discarded.
   This only looks at line[]. symname() would echo into a call's
   argument file, and that file is parsed again.
   sizeof n + 1 has no parentheses, so it stays (sizeof n) + 1. */
static int sizeof_is_expression(int brackets)
{
    int p = lptr;
    char sname[NAMESIZE];
    int k = 0;
    char c;

    while (line[p] == ' ' || line[p] == '\t')
        p++;
    if (line[p] == 0)
        return 0;
    while (line[p] == '*') {
        p++;
        while (line[p] == ' ' || line[p] == '\t')
            p++;
        if (line[p] == 0)
            return 0;
    }
    c = line[p];
    if (c == '"' || c == ')' )
        return 0;
    if (c == '\'' || c == '(' || c == '.' || numeric(c))
        return 1;
    if (alpha(c) == 0)
        return 1;
    while (an(line[p])) {
        if (k < (NAMESIZE - 1))
            sname[k++] = line[p];
        p++;
    }
    sname[k] = 0;
    /* L"..." is sized as a string. L'...' in parentheses is an
       expression. Without parentheses it is one constant, so
       sizeof L'A' + 1 stays (sizeof L'A') + 1. */
    if (strcmp(sname, "L") == 0 && (line[p] == '"' || line[p] == '\'')) {
        if (line[p] == '"')
            return 0;
        return brackets;
    }
    if (sizeof_type_word(sname))
        return 0;
    /* No parentheses: the operand is one unary expression (sizeof n + 1). */
    if (brackets == 0)
        return 0;
    while (line[p] == ' ' || line[p] == '\t')
        p++;
    c = line[p];
    if (c == 0 || c == ')' || c == '.' || (c == '-' && line[p + 1] == '>'))
        return 0;
    return 1;
}

/* Parse an assignment-expression and drop its code. The type stays in lval. */
static int discard_expr(LVALUE *lval)
{
    char *before, *start;
    int savesp = Zsp;
    int k;

    setstage(&before, &start);
    k = heir1(lval);
    clearstage(before, 0);
    Zsp = savesp;
    return k;
}

/* Compatible types for _Generic, at every level.
   A pointer, an array, a function return, and each parameter are walked.
   short, _Bool, character signedness, qualifiers, far, and a struct or union tag
   are compared here. type_matches ignores array length and isshort, and it
   treats an array as a pointer, so it is not the predicate.
   An array length counts when both are known. -1 is an unknown length and
   stays compatible with any length (C11 6.2.7).
   An enum is its underlying type, which may be a fixed type other than int.
   enum_tag is compared only when both sides carry one, so the enum matches
   that underlying type and two different enums stay distinct. isconst is
   the qualifier written on the declaration, so enum E and const enum E
   stay distinct. An old-style parameter list
   stays unspecified. */
static int generic_same_type(Type *a, Type *b)
{
    int i;

    if (a == NULL || b == NULL)
        return 0;
    if (a->kind != b->kind)
        return 0;
    if (a->isunsigned != b->isunsigned)
        return 0;
    if (a->isshort != b->isshort)
        return 0;
    if (a->isbool != b->isbool)
        return 0;
    if (a->kind == KIND_CHAR && a->explicitly_signed != b->explicitly_signed)
        return 0;
    if (a->isvolatile != b->isvolatile)
        return 0;
    /* The declaration carries the qualifier the user wrote. The tag's
       synthetic isconst is not copied onto it, so this compare is normal.
       enum E matches int. const enum E matches const int, not enum E. */
    if (a->isconst != b->isconst)
        return 0;
    if (a->isfar != b->isfar)
        return 0;
    if (a->kind == KIND_STRUCT && a->isstruct != b->isstruct)
        return 0;
    if ((a->tag != NULL || b->tag != NULL) && a->tag != b->tag)
        return 0;
    if (a->enum_tag != NULL && b->enum_tag != NULL
        && strcmp(a->enum_tag, b->enum_tag) != 0)
        return 0;
    if (a->kind == KIND_ARRAY && a->len != -1 && b->len != -1 && a->len != b->len)
        return 0;
    if ((a->ptr != NULL || b->ptr != NULL) && generic_same_type(a->ptr, b->ptr) == 0)
        return 0;
    if ((a->return_type != NULL || b->return_type != NULL)
        && generic_same_type(a->return_type, b->return_type) == 0)
        return 0;
    if (a->funcattrs.oldstyle == 0 && b->funcattrs.oldstyle == 0
        && (a->parameters != NULL || b->parameters != NULL)) {
        if (a->parameters == NULL || b->parameters == NULL)
            return 0;
        if (array_len(a->parameters) != array_len(b->parameters))
            return 0;
        for (i = 0; i < (int)array_len(a->parameters); i++) {
            Type *pa = array_get_byindex(a->parameters, i);
            Type *pb = array_get_byindex(b->parameters, i);

            if (generic_same_type(pa, pb) == 0)
                return 0;
        }
    }
    return 1;
}

/* Lvalue conversion for an expression operand. A type name is not converted. */
static Type *generic_converted(LVALUE *ev)
{
    Type *ctype = ev->ltype;
    Type *ccopy;

    if (ctype == NULL)
        return NULL;
    /* A comparison's codegen tag is the flag or the byte test. The result is int. */
    if (ctype->kind == KIND_CARRY
        || ev->binop == zeq || ev->binop == zne || ev->binop == zlt
        || ev->binop == zgt || ev->binop == zle || ev->binop == zge)
        ctype = type_int;
    if (ctype->kind == KIND_ARRAY)
        ccopy = make_pointer(ctype->ptr);
    else if (ctype->kind == KIND_FUNC)
        ccopy = make_pointer(ctype);
    else {
        ccopy = CALLOC(1, sizeof(*ccopy));
        *ccopy = *ctype;
    }
    ccopy->isconst = 0;
    ccopy->isvolatile = 0;
    return ccopy;
}

/* C11 _Generic(controlling, type: expression, ..., default: expression).
   The controlling operand is not evaluated. An expression loses top-level
   qualifiers, and an array or a function becomes a pointer. A type name is
   kept as written. Only the selected expression is left in the stage.
   Returns the selected expression's lvalue flag. */
int generic_selection(LVALUE *lval)
{
    Type *ctype;
    LVALUE chosen = {0}, dflt = {0}, operand = {0};
    int have_chosen = 0, have_default = 0;
    int k_chosen = 0, k_default = 0;
    char *def_before = NULL, *def_start = NULL;
    int def_sp = 0, def_staged = 0;

    needchar('(');
    /* `(far + near)` is a sum. A type-name is closed by the comma. */
    if ((ctype = parse_abstract_type(',')) == NULL) {
        discard_expr(&operand);
        ctype = generic_converted(&operand);
        if (ctype == NULL) {
            errorfmt("_Generic needs a controlling expression", 0);
            ctype = type_int;
        }
    }
    needchar(',');
    for (;;) {
        Type *assoc = NULL;
        int is_default = 0;
        LVALUE e = {0};

        if (amatch("default")) {
            is_default = 1;
            if (have_default)
                errorfmt("_Generic has more than one default association", 0);
        } else if ((assoc = parse_expr_type()) == NULL) {
            errorfmt("_Generic expects a type name or default", 0);
            break;
        }
        needchar(':');
        if (is_default && !have_default && !have_chosen) {
            /* A later typed match replaces this. Keep the code staged. */
            def_sp = Zsp;
            setstage(&def_before, &def_start);
            k_default = heir1(&dflt);
            def_staged = 1;
            have_default = 1;
        } else if (!is_default && !have_chosen && generic_same_type(ctype, assoc)) {
            if (def_staged) {
                clearstage(def_before, 0);
                Zsp = def_sp;
                def_staged = 0;
            }
            k_chosen = heir1(&chosen);
            have_chosen = 1;
        } else {
            if (is_default)
                have_default = 1;
            discard_expr(&e);
        }
        if (!cmatch(','))
            break;
    }
    needchar(')');
    if (have_chosen) {
        *lval = chosen;
        return k_chosen;
    }
    if (def_staged) {
        /* Direct mode started this stage. Flush it. Inside a caller stage, leave it. */
        if (def_before == NULL)
            clearstage(def_before, def_start);
        *lval = dflt;
        return k_default;
    }
    errorfmt("No _Generic association matches the controlling type", 0);
    memset(lval, 0, sizeof(*lval));
    lval->ltype = type_int;
    lval->val_type = KIND_INT;
    lval->ptr_type = KIND_NONE;
    lval->is_const = 1;
    lval->const_val = 0;
    vconst(0);
    return 0;
}

/* Parse a sizeof operand as an expression. Keep the type, drop the code. */
static void size_of_expression(LVALUE *lval)
{
    char *before, *start;
    LVALUE ev = {0};
    int savesp = Zsp;

    setstage(&before, &start);
    heir1(&ev);
    clearstage(before, 0);
    Zsp = savesp;
    if (ev.ltype == NULL) {
        errorfmt("Cannot evaluate sizeof", 0);
        lval->const_val = 2;
        return;
    }
    /* A comparison's codegen tag is the flag or the byte test. The
       result type is int. */
    if (ev.ltype->kind == KIND_CARRY
        || ev.binop == zeq || ev.binop == zne || ev.binop == zlt
        || ev.binop == zgt || ev.binop == zle || ev.binop == zge)
        lval->const_val = type_int->size;
    else
        lval->const_val = ev.ltype->size;
    /* sizeof(*(p)) is an expression. A negative size is an incomplete
       pointee. A function's size is 0, so this does not reject one. */
    if (lval->const_val < 0)
        errorfmt("sizeof of incomplete type", 1);
}

/* Bytes in a wide string, including the terminating 0. Adjacent
   L"..." pieces are one literal. A following narrow string is an error. */
static int wide_string_bytes(void)
{
    int units = 0;

    gch();
    if (cmatch('"') == 0)
        return 2;
    for (;;) {
        while (ch() != '"') {
            if (ch() == 0) {
                raw_string_eol();
                break;
            }
            wide_unit();
            units++;
        }
        gch();
        blanks();
        if (ch() == 'L' && nch() == '"') {
            gch();
            if (cmatch('"') == 0)
                break;
            continue;
        }
        if (ch() == '"')
            errorfmt("Cannot concatenate a wide string with a string", 1);
        break;
    }
    return (units + 1) * 2;
}

/* Perform a sizeof (works on variables as well */
void size_of(LVALUE* lval)
{
    char sname[NAMESIZE];
    int length;
    Type *type;
    SYMBOL *ptr;
    int          deref = 0;
    int     brackets = 0;
    int      applied = 0;
    int       as_expr = 0;

    if ( rcmatch('(')) {
        brackets = 1;
        needchar('(');        
    }
    /* An expression is parsed and discarded. A type, a string, or a
       plain name stays on the path below. */
    if (sizeof_is_expression(brackets)) {
        size_of_expression(lval);
    } else {
    while ( cmatch('*') ) {
        deref++;
    }
    lval->ltype = type_int;
    lval->ptr_type = KIND_NONE;

    {
        int save_fps = buffer_fps_num;
        int save_errs;
        int named = 0;
        int closed = 0;
        int bad;
        int object;
        int keep;

        /* A call copies each token and parses the copy. Keep this
           look-ahead out of that copy until the operand is a type-name.
           `(far + near)` and `(far * near)` are expressions.
           sizeof far and sizeof *far name an object when one is in
           scope. With no object, sizeof far, sizeof int, and
           sizeof typeof(long) are the type, parentheses or not.
           sizeof(far) is that object when far is in scope, and far int
           when it is not. sizeof(far int) is the type either way.
           A closing parenthesis is required only when sizeof wrote one. */
        buffer_fps_num = 0;
        save_errs = spec_errs;
        spec_quiet++;
        line_spec_begin();
        type = parse_expr_type();
        if (type != NULL) {
            named = type->name[0] != 0;
            closed = rcmatch(')');
        }
        bad = spec_errs != save_errs;
        spec_quiet--;
        object = cast_spec_is_object();
        keep = type != NULL && deref == 0 && !named && (brackets ? closed : 1)
            && object == 0 && bad == 0;
        /* Stars were already counted. The expression parse starts at
           the name, so a leading * stays on the symbol path. */
        as_expr = brackets && deref == 0 && keep == 0
            && (type != NULL || bad);
        buffer_fps_num = save_fps;
        /* sizeof(int[n]) parsed a type and failed. Report that, rather
           than an expression that starts at the type keyword. An
           in-scope object stays on the expression path. */
        if (bad && object == 0 && type != NULL && keep == 0) {
            line_spec_reject();
            type = parse_expr_type();
            as_expr = 0;
        } else if (keep) {
            line_spec_copy();
            line_spec_accept();
        } else {
            line_spec_reject();
            type = NULL;
        }
    }
    if (as_expr) {
        size_of_expression(lval);
    } else if ( type != NULL ) {
        if ( deref && type->kind != KIND_PTR ) {
            UT_string *str;
            utstring_new(str);
            type_describe(type, str);
            errorfmt("sizeof expects a pointer but got %s", 1, utstring_body(str) );
            utstring_free(str);
            lval->const_val = 2;
            lval->is_const = 1;
            return;
        }
        while ( deref && type ) {
            Type *next = type->ptr;
            type = next;
            deref--;
        }
        if ( type == NULL ) {
            lval->const_val = 2;
            lval->is_const = 1;            
            errorfmt("Cannot dereference far enough, assuming size of 2",1);
        } else {
            if ( type->size < 0 )
                errorfmt("sizeof of incomplete type", 1);
            lval->const_val = type->size;
        }
    } else if (cmatch('"')) { /* Check size of string */
        length = 1; /* Always at least one */
        do
        {
            while (!cmatch('"')) {
                if (peek_ucn()) {
                    unsigned char ub[4];

                    gch();
                    length += utf8_bytes(read_ucn(), ub);
                } else {
                    length++;
                    litchar();
                }
            };
            /* Keep going for "concatenated" "strings" */
            if (!cmatch('"')) {
                break;
            }
            /* But correct the opening quotes */
            length--;
        } while (1);
        blanks();
        if (ch() == 'L' && nch() == '"')
            errorfmt("Cannot concatenate a string with a wide string", 1);
        lval->const_val = length;
        if ( deref ) 
            lval->const_val = 1;
    } else if (ch() == 'L' && nch() == '\'') {
        LVALUE lit = {0};

        /* One wide character. The size is wchar_t, not the value. */
        pstr(&lit);
        lval->const_val = 2;
    } else if (ch() == 'L' && nch() == '"') {
        lval->const_val = wide_string_bytes();
        if (deref)
            lval->const_val = 2;
    } else if (symname(sname)) { /* Size of an object */
        Type *type;
        if (((ptr = findloc(sname)) != NULL) || ((ptr = findstc(sname)) != NULL) || ((ptr = findglb(sname)) != NULL)) {
            type = ptr->ctype;
            if ( type->kind != KIND_FUNC && ptr->ident != ID_MACRO && type->size < 0 )
                errorfmt("sizeof of incomplete type", 1);
            lval->const_val = type->size;
            
            if (type->kind != KIND_FUNC && ptr->ident != ID_MACRO) {
                if ( type->kind == KIND_PTR && type->ptr->kind == KIND_STRUCT ) {
                    type = type->ptr;
                }
                if (type->kind != KIND_STRUCT ) {
                } else {
                    Type *mptr;

                    /* We're a member of a structure */
                    do {
                        if ( (mptr = get_member(type->kind == KIND_STRUCT ? type->tag : type->ptr->tag) ) != NULL ) {
                            type = mptr;
                            if ( ( mptr->kind == KIND_PTR || mptr->kind == KIND_CPTR) && deref ) {
                                // Do nothing
                            } else {
                                // tag_sym->size = numner of elements
                                lval->const_val = mptr->size;
                            }
                        } else {
                            lval->const_val = type->size;
                        }
                    } while ( mptr && ( (mptr->kind == KIND_STRUCT && rcmatch('.')) ||
                                      ( ispointer(mptr) && mptr->ptr->kind == KIND_STRUCT && rmatch2("->"))) );
                }
                /* Check for index operator on array */
                if (type->kind == KIND_ARRAY ) {
                    if (rcmatch('[')) {
                        double val;
                        Kind valtype;
                        needchar('[');
                        constexpr(&val, &valtype,  1);
                        needchar(']');
                        deref++;
                        lval->const_val = type->size / type->len;
                    }
                }
                while ( deref && type ) {
                    applied = 1;
                    lval->const_val = type->size;
                    type = type->ptr;  
                    if ( type ) {
                        lval->const_val = type->size;
                    } 
                    deref--;                         
                }
                /* sizeof *p and sizeof(*p) take this path. The pointer's
                   own size is checked above, before the dereference, so
                   the incomplete pointee has to be checked here. */
                if ( applied && lval->const_val < 0 )
                    errorfmt("sizeof of incomplete type", 1);
            } else {
                lval->const_val = 2;
            }
        } else if (strcmp(sname, "nullptr") == 0) {
            /* A bare sizeof(nullptr). The name is not an object, and this
               path does not parse an expression. nullptr is a void pointer. */
            lval->const_val = make_pointer(type_void)->size;
        } else {
            errorfmt("Unknown symbol: %s", 1, sname);
        }
    }
    } /* type, string, or plain name */
    if ( brackets )
        needchar(')');
    /* sizeof yields size_t. On this target that is unsigned int.
       The expression path does not set the type above.
       A both-constant fold subtracts through zdouble unless the exact
       integer is set, so (sizeof(int) - 3) < 0 would stay true. */
    lval->ltype = type_uint;
    lval->is_const = 1;
    lval->val_type = KIND_INT;
    lval->ptr_type = KIND_NONE;
    if (lval->const_val >= 0) {
        lval->int_const_valid = 1;
        lval->int_const_val = (uint64_t)lval->const_val;
        NormaliseIntegerConstant(lval);
    }
    vconst(lval->const_val);
}

static Type *get_member(Type *tag)
{
    char sname[NAMESIZE];
    Type *member;;

    if (cmatch('.') == NO && match("->") == NO)
        return NULL;

    if (symname(sname) && (member = find_tag_field(tag, sname, NULL))) {
        return member;
    }
    errorfmt("Unknown member: %s", 1, sname);
    return NULL;
}




/* Fraction bits start at bit 62. A set guard bit rounds away from
   zero. A carry out of an all-ones fraction increments the exponent
   instead of landing on the sign bit. */
static uint64_t hex_round_frac(uint64_t sig, int *exp, int frac_bits)
{
    int guard_at;
    uint64_t frac;
    uint64_t limit;

    if (sig == 0 || frac_bits <= 0)
        return 0;
    guard_at = 62 - frac_bits;
    frac = sig >> (guard_at + 1);
    if (frac_bits < 63)
        frac &= ((uint64_t)1 << frac_bits) - 1;
    if (guard_at >= 0 && ((sig >> guard_at) & 1)) {
        frac++;
        limit = (uint64_t)1 << frac_bits;
        if (frac == limit) {
            frac = 0;
            *exp += 1;
        }
    }
    return frac;
}

static void hex_store_bytes(unsigned char fa[], int offs, int nbytes, uint64_t frac, int sign)
{
    int i;

    for (i = 0; i < nbytes; i++)
        fa[offs + i] = (unsigned char)((frac >> (8 * i)) & 0xff);
    fa[offs + nbytes - 1] &= 0x7f;
    if (sign)
        fa[offs + nbytes - 1] |= 0x80;
}

static void hex_pack_genmath(unsigned char fa[], int offs, int nbytes, int bias, int sign, uint64_t sig, int exp, int keep_sign)
{
    long long biased;
    uint64_t frac;
    int local = exp;

    if (sig == 0) {
        if (keep_sign && sign)
            fa[offs + nbytes - 1] = 0x80;
        return;
    }
    frac = hex_round_frac(sig, &local, nbytes * 8 - 1);
    biased = (long long)bias + local;
    if (biased <= 0) {
        if (keep_sign && sign)
            fa[offs + nbytes - 1] = 0x80;
        return;
    }
    if (biased > 255)
        biased = 255;
    hex_store_bytes(fa, offs, nbytes, frac, sign);
    fa[offs + nbytes] = (unsigned char)biased;
}

static void hex_pack32(unsigned char fa[], uint32_t word)
{
    fa[0] = (unsigned char)(word & 0xff);
    fa[1] = (unsigned char)((word >> 8) & 0xff);
    fa[2] = (unsigned char)((word >> 16) & 0xff);
    fa[3] = (unsigned char)((word >> 24) & 0xff);
}

void hex_pack(enum maths_mode mode, int sign, uint64_t sig, int exp, unsigned char fa[])
{
    int local = exp;
    uint64_t frac;
    long long biased;
    uint32_t word;

    memset(fa, 0, MAX_MANTISSA_SIZE + 1);
    switch (mode) {
    case MATHS_IEEE:
        if (sig == 0) {
            hex_pack32(fa, sign ? 0x80000000u : 0);
            return;
        }
        frac = hex_round_frac(sig, &local, 23);
        biased = 126LL + local;
        if (biased <= 0)
            word = sign ? 0x80000000u : 0;
        else if (biased >= 255)
            word = sign ? 0xff800000u : 0x7f800000u;
        else
            word = (sign ? 0x80000000u : 0) | ((uint32_t)biased << 23) | (uint32_t)(frac & 0x7fffff);
        hex_pack32(fa, word);
        break;
    case MATHS_IEEE16:
        if (sig == 0) {
            fa[1] = sign ? 0x80 : 0;
            return;
        }
        frac = hex_round_frac(sig, &local, 10);
        biased = 14LL + local;
        if (biased <= 0) {
            fa[1] = sign ? 0x80 : 0;
        } else if (biased >= 31) {
            fa[1] = sign ? 0xfc : 0x7c;
        } else {
            word = (sign ? 0x8000u : 0) | ((uint32_t)biased << 10) | (uint32_t)(frac & 0x3ff);
            fa[0] = (unsigned char)(word & 0xff);
            fa[1] = (unsigned char)((word >> 8) & 0xff);
        }
        break;
    case MATHS_MBFS:
        if (sig == 0) {
            hex_pack32(fa, sign ? 0x00800000u : 0);
            return;
        }
        frac = hex_round_frac(sig, &local, 23);
        biased = 128LL + local;
        if (biased <= 0)
            word = sign ? 0x00800000u : 0;
        else {
            if (biased > 255)
                biased = 255;
            word = ((uint32_t)biased << 24) | (sign ? 0x00800000u : 0) | (uint32_t)(frac & 0x7fffff);
        }
        hex_pack32(fa, word);
        break;
    case MATHS_MBF40:
        hex_pack_genmath(fa, 0, 4, 128, sign, sig, exp, 1);
        break;
    case MATHS_MBF64:
        hex_pack_genmath(fa, 0, 7, 128, sign, sig, exp, 1);
        break;
    case MATHS_AM9511:
        if (sig == 0)
            return;
        frac = hex_round_frac(sig, &local, 23);
        if (local < -64)
            return;
        if (local > 63)
            local = 63;
        word = 0x800000u | (uint32_t)(frac & 0x7fffff);
        word |= ((uint32_t)local & 0x7fu) << 24;
        if (sign)
            word |= 0x80000000u;
        hex_pack32(fa, word);
        break;
    case MATHS_Z88:
        hex_pack_genmath(fa, c_fp_fudge_offset, c_fp_mantissa_bytes, c_fp_exponent_bias, sign, sig, exp, 0);
        break;
    default:
        hex_pack_genmath(fa, c_fp_fudge_offset, c_fp_mantissa_bytes, c_fp_exponent_bias, sign, sig, exp, 0);
        break;
    }
}

static struct {
    int valid;
    int sign;
    int exp;
    uint64_t sig;
} hex_note;

void note_hex_constant(const LVALUE *lval)
{
    if (lval && lval->is_const && lval->hex_valid && kind_is_floating(lval->val_type)) {
        hex_note.valid = 1;
        hex_note.sign = lval->hex_sign;
        hex_note.exp = lval->hex_exp;
        hex_note.sig = lval->hex_sig;
    } else {
        hex_note.valid = 0;
    }
}

int take_hex_constant(int *sign, int *exp, uint64_t *sig)
{
    int ok = hex_note.valid;

    if (ok) {
        *sign = hex_note.sign;
        *exp = hex_note.exp;
        *sig = hex_note.sig;
    }
    hex_note.valid = 0;
    return ok;
}

void apply_hex_constant(LVALUE *lval)
{
    int sign = 0;
    int exp = 0;
    uint64_t sig = 0;
    int ok = take_hex_constant(&sign, &exp, &sig);

    if (lval && ok && kind_is_floating(lval->val_type)) {
        lval->hex_valid = 1;
        lval->hex_sign = (unsigned char)sign;
        lval->hex_exp = exp;
        lval->hex_sig = sig;
    }
}

void dofloat(enum maths_mode mode,double raw, unsigned char fa[])
{
    switch ( mode ) {
        case MATHS_IEEE:
            dofloat_ieee(raw, fa);
            break;
        case MATHS_MBFS:
            dofloat_mbfs(raw, fa);
            break;
        case MATHS_MBF40:
            dofloat_mbf40(raw, fa);
            break;
        case MATHS_MBF64:
            dofloat_mbf64(raw, fa);
            break;
        case MATHS_IEEE16:
            dofloat_ieee16(raw, fa);
            break;
        case MATHS_AM9511:
            dofloat_am9511(raw, fa);
            break;
        default:
            dofloat_z80(raw, fa);
            break;  
    }
}

static void pack32bit_float(uint32_t val, unsigned char fa[]) 
{
    fa[0] = val & 0xff;
    fa[1] = (val >> 8) & 0xff;
    fa[2] = (val >> 16) & 0xff;
    fa[3] = (val >> 24) & 0xff;
}

static void dofloat_ieee(double raw, unsigned char fa[])
{
    if ( isnan(raw)) {
        // quiet nan: 7FC00000
        // signalling nan: 7F800001
        pack32bit_float(0x7fc00000, fa);
    } else if ( isinf(raw) && raw > 0 ) {
        // positive infinity: 7F800000
        pack32bit_float(0x7f800000, fa);
    } else if ( isinf(raw) && raw < 0 ) {
        // negative infinity: FF800000
        pack32bit_float(0xff800000, fa);
    } else {
        struct fp_decomposed fs = {0};
        uint32_t fp_value = 0;

        decompose_float(raw, &fs);

        // Underflow: biased exponent <= 0 (zero/subnormal range).
        // Our IEEE representation does not include subnormals, so a
        // too-small constant underflows to +/-0 rather than carrying a
        // subnormal pattern.
        if ( fs.exponent <= 0 ) {
            pack32bit_float( fs.sign ? 0x80000000u : 0x00000000u, fa );
            return;
        }
        // Overflow: biased exponent >= 255 -> +/-Inf.
        if ( fs.exponent >= 255 ) {
            pack32bit_float( fs.sign ? 0xff800000u : 0x7f800000u, fa );
            return;
        }

        // Bundle up mantissa
        fp_value = ( ( (uint32_t)fs.mantissa[4]) | ( ((uint32_t)fs.mantissa[5]) << 8) | (((uint32_t)fs.mantissa[6]) << 16))  & 0x007fffff;

        // And now the exponent
        fp_value |= (((uint32_t)fs.exponent) << 23);

        // And the sign bit
        fp_value |= fs.sign ? 0x80000000 : 0x00000000;
        pack32bit_float(fp_value, fa);
    }
}

static void dofloat_ieee16(double raw, unsigned char fa[])
{
    if ( isnan(raw)) {
        fa[0] = 0xff;
        fa[1] = 0xff;
    } else if ( isinf(raw) && raw > 0 ) {
        // positive infinity: 7c00
        fa[0] = 0x00;
        fa[1] = 0x7c;
    } else if ( isinf(raw) && raw < 0 ) {
        // positive infinity: 7c00
        fa[0] = 0x00;
        fa[1] = 0xfc;
    } else {
        struct fp_decomposed fs = {0};
        uint32_t fp_value = 0;
        int saved_exp = c_fp_exponent_bias;
        int saved_mant = c_fp_mantissa_bytes;

        c_fp_exponent_bias = 14;
        c_fp_mantissa_bytes = 2;
        decompose_float(raw, &fs);

        c_fp_exponent_bias = saved_exp;
        c_fp_mantissa_bytes = saved_mant;

        if ( fs.exponent <= 0 ) {
            fa[0] = 0x00;
            fa[1] = fs.sign ? 0x80 : 0x00;
            return;
        }
        if ( fs.exponent >= 31 ) {
            fa[0] = 0x00;
            fa[1] = fs.sign ? 0xfc : 0x7c;
            return;
        }

        // Bundle up mantissa - it's only 10 bits
        fp_value = ((((uint32_t)fs.mantissa[6]) << 3) |  ((((uint32_t)fs.mantissa[5]) >> 5 ) & 0x07) ) & 0x3ff  ;

        // And now the exponent
        fp_value |= (((uint32_t)fs.exponent) << 10) & 0x7c00;

        // And the sign bit
        fp_value |= fs.sign ? 0x8000 : 0x0000;
        fa[0] = fp_value & 0xff;
        fa[1] = (fp_value & 0xff00) >> 8;
    }
}

static void dofloat_mbfs(double raw, unsigned char fa[])
{
    struct fp_decomposed fs = {0};
    uint32_t fp_value = 0;

    decompose_float(raw, &fs);

    if ( fs.exponent <= 0 ) {
        pack32bit_float( fs.sign ? 0x00800000u : 0x00000000u, fa );
        return;
    }
    if ( fs.exponent > 255 ) fs.exponent = 255;

    // Bundle up mantissa
    fp_value = ( ( (uint32_t)fs.mantissa[4]) | ( ((uint32_t)fs.mantissa[5]) << 8) | (((uint32_t)fs.mantissa[6]) << 16))  & 0x007fffff;

    // And now the exponent
    fp_value |= (((uint32_t)fs.exponent) << 24);

    // And the sign bit
    fp_value |= fs.sign ? 0x00800000 : 0x00000000;
    pack32bit_float(fp_value, fa);
}

static void dofloat_am9511(double raw, unsigned char fa[])
{
    struct fp_decomposed fs = {0};
    uint32_t fp_value = 0;

    if ( raw != 0.0 ) {
        decompose_float(raw, &fs);

        if ( fs.exponent < -64 ) {
            pack32bit_float(0, fa);
            return;
        }
        if ( fs.exponent > 63 ) fs.exponent = 0x3f;

        // Bundle up mantissa
        fp_value = (((uint32_t)fs.mantissa[4]) | ( ((uint32_t)fs.mantissa[5]) << 8) | (((uint32_t)fs.mantissa[6]) << 16)) | 0x00800000;

        // And now the exponent
        fp_value |= ((((uint32_t)fs.exponent) << 24) & 0x7f000000);

        // And the sign bit
        fp_value |= fs.sign ? 0x80000000 : 0x00000000;
    }
    pack32bit_float(fp_value, fa);
}


static void dofloat_mbf64(double raw, unsigned char fa[])
{
    struct fp_decomposed fs = {0};

    decompose_float(raw, &fs);

    if ( fs.exponent <= 0 ) {
        memset(fa, 0, 8);
        if ( fs.sign ) fa[6] |= 0x80;
        return;
    }
    if ( fs.exponent > 255 ) fs.exponent = 255;

    memcpy(fa, fs.mantissa, 7);
    fa[6] |= fs.sign ? 0x80 : 00;
    fa[7] = fs.exponent;
}


static void dofloat_mbf40(double raw, unsigned char fa[])
{
    struct fp_decomposed fs = {0};

    decompose_float(raw, &fs);

    if ( fs.exponent <= 0 ) {
        memset(fa, 0, 5);
        if ( fs.sign ) fa[3] |= 0x80;
        return;
    }
    if ( fs.exponent > 255 ) fs.exponent = 255;

    memcpy(fa, fs.mantissa + 3, 4);
    fa[3] |= fs.sign ? 0x80 : 00;
    fa[4] = fs.exponent;
}

static void dofloat_z80(double raw, unsigned char fa[])
{
    struct fp_decomposed fs = {0};
    int      offs = MAX_MANTISSA_SIZE - c_fp_mantissa_bytes;
    int      i;

    decompose_float(raw, &fs);

    if ( fs.exponent <= 0 ) {
        memset(fa, 0, MAX_MANTISSA_SIZE + 1);
        return;
    }
    if ( fs.exponent > 255 ) fs.exponent = 255;

    for ( i = offs; i < MAX_MANTISSA_SIZE ; i++ ) {
        fa[i - offs + c_fp_fudge_offset] = fs.mantissa[i];
    }
    fa[i - offs -1 + c_fp_fudge_offset] |= fs.sign ? 0x80 : 0;
    fa[i - offs + c_fp_fudge_offset] = fs.exponent;
}


static void decompose_float(double raw, struct fp_decomposed *fs)
{
    double norm;
    double x = fabs(raw);
    double exp = log(x) / log(2);
    double ipart;
    int i;
    int mant_bytes = c_fp_mantissa_bytes;
    int exp_bias = c_fp_exponent_bias;

    fs->sign = 0;
    fs->exponent = 0;

    for ( i = 0; i < MAX_MANTISSA_SIZE; i++ ) {
       fs->mantissa[i] = 0;
    }

    if (mant_bytes > MAX_MANTISSA_SIZE ) {
        mant_bytes = MAX_MANTISSA_SIZE;
    }

    if (x == 0.0) {
        memset(fs->mantissa, 0, MAX_MANTISSA_SIZE + 1);
        return;
    }
    if ( modf(exp, &ipart) == 0.0 ) {
        exp = ceil(exp) + 1;
    } else {
        exp = ceil(exp);
    }

    norm = x / pow(2, exp);

    /* A bias of INT_MAX must not overflow the signed add. AM9511 keeps a
       negative exponent, so the result is only limited to the int range. */
    {
        long long sum = (long long)exp_bias;

        if (exp > 1.0e6)
            sum += 1000000LL;
        else if (exp < -1.0e6)
            sum -= 1000000LL;
        else
            sum += (long long)exp;
        if (sum > INT_MAX)
            sum = INT_MAX;
        else if (sum < INT_MIN)
            sum = INT_MIN;
        fs->exponent = (int)sum;
    }
    for (i = 0; i < (mant_bytes * 2) + 1; i++) {
        double mult = norm * 16.;
        double res = floor(mult);
        unsigned char bit = res;

        if (i == 0 && raw > 0)
            bit -= 8;
        if (i == mant_bytes * 2) {
            if (bit > 7) {
                int carry = 1;
                for (i = MAX_MANTISSA_SIZE - mant_bytes; i < MAX_MANTISSA_SIZE; i++) {
                    int res = fs->mantissa[i] + carry;

                    fs->mantissa[i] = res % 256;
                    carry = res / 256;
                }
            }
            break;
        }
        if (i % 2 == 0) {
            fs->mantissa[(MAX_MANTISSA_SIZE-1) - i / 2] = (bit << 4);
        } else {
            fs->mantissa[(MAX_MANTISSA_SIZE-1) - i / 2] |= (bit & 0x0f);
        }
        norm = mult - res;
    }
    if ( raw < 0 ) {
        fs->sign = 1;
    }
}


/* The list only grows, and only `written` changes on an element already
   in it. A hit drops the tail and puts those flags back. A miss keeps
   the elements the ordinary parse still references. */
void bigconst_mark_save(struct bigconst_mark *m)
{
    elem_t *elem;
    elem_t *tail = NULL;
    int n = 0;

    LL_FOREACH(bigconst_queue, elem) {
        tail = elem;
        n++;
    }
    m->n = n;
    m->tail = tail;
    m->flags = NULL;
    if (n == 0)
        return;
    m->flags = MALLOC((size_t)n);
    if (m->flags == NULL) {
        fprintf(stderr, "Out of memory saving the big-constant queue\n");
        ccabort();
    }
    n = 0;
    LL_FOREACH(bigconst_queue, elem)
        m->flags[n++] = (unsigned char)(elem->written ? 1 : 0);
}

void bigconst_mark_restore(struct bigconst_mark *m)
{
    elem_t *elem;
    elem_t *tail = m->tail;
    elem_t *next;
    int i;

    if (m->n == 0) {
        if (tail != NULL) {
            fprintf(stderr, "Big-constant snapshot is empty but has a tail\n");
            ccabort();
        }
        elem = bigconst_queue;
        bigconst_queue = NULL;
        while (elem != NULL) {
            next = elem->next;
            free(elem);
            elem = next;
        }
    } else {
        i = 0;
        for (elem = bigconst_queue; elem != NULL && elem != tail; elem = elem->next)
            i++;
        if (elem != tail || tail == NULL || i + 1 != m->n) {
            fprintf(stderr, "Big-constant queue changed shape during a speculative parse\n");
            ccabort();
        }
        i = 0;
        for (elem = bigconst_queue; ; elem = elem->next) {
            elem->written = m->flags[i];
            i++;
            if (elem == tail)
                break;
        }
        elem = tail->next;
        tail->next = NULL;
        while (elem != NULL) {
            next = elem->next;
            free(elem);
            elem = next;
        }
    }
    FREENULL(m->flags);
    m->n = 0;
    m->tail = NULL;
}

void bigconst_mark_keep(struct bigconst_mark *m)
{
    FREENULL(m->flags);
    m->n = 0;
    m->tail = NULL;
}

elem_t *get_elem_for_fa(unsigned char fa[], double value) 
{
    elem_t  *elem;

    LL_FOREACH(bigconst_queue, elem ) {
        /* fa[MAX_MANTISSA_SIZE] holds the mbf64 exponent. Matching the
           mantissa alone makes 0.5 and 0.25 the same constant. */
        if ( elem->kind == KIND_DOUBLE && memcmp(elem->fa, fa, MAX_MANTISSA_SIZE + 1) == 0 ) {
            return elem;
        }
    }
    elem = MALLOC(sizeof(*elem));
    elem->kind = KIND_DOUBLE;
    elem->litlab = getlabel();
    elem->value = value;
    elem->written = 0;
    memcpy(elem->fa, fa, MAX_MANTISSA_SIZE+1);
    LL_APPEND(bigconst_queue, elem);
    return elem;
}

void indicate_constant_written(int litlab)
{
    elem_t  *elem;

    LL_FOREACH(bigconst_queue, elem ) {
        if ( elem->litlab == litlab ) {
            elem->written = 1;
        }
    }
}

elem_t *get_elem_for_buf(char *str, double value) 
{
    elem_t  *elem;

    LL_FOREACH(bigconst_queue, elem ) {
        if ( elem->kind == KIND_DOUBLE && strcmp(elem->str, str) == 0 ) {
            return elem;
        }
    }
    elem = MALLOC(sizeof(*elem));
    elem->kind = KIND_DOUBLE;
    elem->litlab = getlabel();
    elem->value = value;
    elem->written = 0;
    strcpy(elem->str,str);
    LL_APPEND(bigconst_queue, elem);
    return elem;
}


elem_t *get_elem_for_llong(char buf[8]) 
{
    elem_t  *elem;

    LL_FOREACH(bigconst_queue, elem ) {
        if ( elem->kind == KIND_LONGLONG && memcmp(elem->fa, buf, 8) == 0 ) {
            return elem;
        }
    }
    elem = MALLOC(sizeof(*elem));
    elem->kind = KIND_LONGLONG;
    elem->litlab = getlabel();
    elem->written = 0;
    memcpy(elem->fa, buf, 8);
    LL_APPEND(bigconst_queue, elem);
    return elem;
}



void write_constant_queue(void)
{
    elem_t  *elem;

    LL_FOREACH(bigconst_queue, elem ) {
        if ( elem->written ) {
            gen_switch_section(c_rodata_section);
            prefix();
            queuelabel(elem->litlab);
            nl();
            if ( elem->kind == KIND_DOUBLE) {
                if ( c_double_strings ) {
                    defmesg(); outstr(elem->str); outstr("\"\n");
                    defbyte(); outdec(0); nl();
                } else {
                    char   buf[128];
                    int    i, offs;

                    for ( i = 0, offs = 0; i < c_fp_size; i++) {
                        offs += snprintf(buf + offs, sizeof(buf) - offs,"%s0x%02x", i != 0 ? "," : "", elem->fa[i]);
                    }
                    //outfmt("\t;%lf ref: %d written: %d\n",elem->value,elem->refcount, elem->written);
                    outfmt("\t;%Lf\n",elem->value);
                    outfmt("\tdefb\t%s\n", buf);
                }
            } else {
                char   buf[128];
                int    i, offs;
                for ( i = 0, offs = 0; i < 8; i++) {
                    offs += snprintf(buf + offs, sizeof(buf) - offs,"%s0x%02x", i != 0 ? "," : "", elem->fa[i]);
                }
                outfmt("\tdefb\t%s\n", buf);
            }
        }
    }
    nl();
}

static void load_llong_bits_into_acc(uint64_t v)
{
    uint64_t l;
    char    buf[8];
    elem_t *elem;

    l = v & 0xffffffff;
    buf[0] = (l % 65536) % 256;
    buf[1] = (l % 65536) / 256;
    buf[2] = (l / 65536) % 256;
    buf[3] =  (l / 65536) / 256;
    l = (v >> 32) & 0xffffffff;
    buf[4] = (l % 65536) % 256;
    buf[5] = (l % 65536) / 256;
    buf[6] = (l / 65536) % 256;
    buf[7] =  (l / 65536) / 256;

    elem = get_elem_for_llong(buf);
    elem->written = 1;
    immedlit(elem->litlab,0);
    nl();
    callrts("l_i64_load");
}

void load_llong_into_acc(zdouble val)
{
    uint64_t v;

    if (val < 0)
        v = (uint64_t)(int64_t)val;
    else
        v = (uint64_t)val;

    load_llong_bits_into_acc(v);
}

void load_llong_bits_into_acc_exact(uint64_t val)
{
    load_llong_bits_into_acc(val);
}


void load_fixed(LVALUE *lval)
{
    if ( lval->val_type == KIND_ACCUM16) {
        int16_t val = ((int16_t)((lval->const_val) / (1.0 / 256.0) + ((lval->const_val) >= 0 ? 0.5 : -0.5)));
        vconst(val);
    } else {
        int32_t val = ((int32_t)((lval->const_val) / (1.0 / 65536.0) + ((lval->const_val) >= 0 ? 0.5 : -0.5))); 
        vlongconst(val);
    }
}


void load_double_into_fa(LVALUE *lval)
{            
    unsigned char    fa[MAX_MANTISSA_SIZE+1] = {0};
    elem_t          *elem;
    memset(fa, 0, sizeof(fa));
    
    if ( c_double_strings ) {
        char  buf[40];
        snprintf(buf, sizeof(buf), "%Lf", lval->const_val);
        elem = get_elem_for_buf(buf, lval->const_val);
        immedlit(elem->litlab,0);
        nl();
        callrts("__atof2");
        WriteDefined("math_atof", 1);
    } else {
        if (lval->hex_valid) {
            enum maths_mode mode = lval->val_type == KIND_FLOAT16 ? MATHS_IEEE16 : c_maths_mode;

            hex_pack(mode, lval->hex_sign, lval->hex_sig, lval->hex_exp, fa);
        } else {
            dofloat(c_maths_mode,lval->const_val, fa);
            if ( lval->val_type == KIND_FLOAT16 )
                dofloat_ieee16(lval->const_val, fa);
        }
        if ( lval->val_type == KIND_FLOAT16 ) {
            vconst(fa[1] << 8 | fa[0]);
        } else if ( c_fp_size == 4 ) {
            vconst(fa[1] << 8 | fa[0]);
            const2(fa[3] << 8 | fa[2]);
        } else {
            elem = get_elem_for_fa(fa,lval->const_val);
            immedlit(elem->litlab,0);
            nl();
            callrts("dload");
        }
    }
}
