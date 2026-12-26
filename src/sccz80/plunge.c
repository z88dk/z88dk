/*
 *      Small C+ Compiler
 *
 *      Plunging routines
 *
 *      $Id: plunge.c,v 1.12 2016-03-29 13:39:44 dom Exp $
 */

#include "ccdefs.h"
#include <limits.h>
#include <setjmp.h>

/*
 * skim over text adjoining || and && operators
 */
int skim(char* opstr, void (*testfuncz)(LVALUE* lval, int label), void (*testfuncq)(int label), int dropval, int endval, int (*heir)(LVALUE* lval), LVALUE* lval)
{
    int droplab, endlab, hits, k;
    int all_const = 1;
    int const_result = opstr[0] == '&' ? 1 : 0;
    int saved_uchar = c_uchar_cast;
    int saved_tr = c_trunc_uchar;
    int pending_sx = 0;

    hits = 0;
    while (1) {
        k = plnge1(heir, lval);
        /* The operator is recorded after its right operand. a&&b&&c is
           a, b, LAND, c, LAND. A lone operand emits nothing. */
        if (pending_sx) {
            sx_ev_bin(pending_sx);
            pending_sx = 0;
        }
        if (k == 0 && lval->is_const) {
            int value = lval->const_val != 0;
            if (opstr[0] == '&')
                const_result = const_result && value;
            else
                const_result = const_result || value;
        } else {
            all_const = 0;
        }
        if (streq(line + lptr, opstr) == 2) {
            inbyte();
            inbyte();
            pending_sx = (opstr[0] == '&') ? SXOP_LAND : SXOP_LOR;
            /* A later &&/|| operand is tested, not truncated. 200+56 is
               true as an int and false once the low byte is kept. */
            c_uchar_cast = 0;
            c_trunc_uchar = 0;
            if (hits == 0) {
                hits = 1;
                droplab = getlabel();
            }
            dropout(k, testfuncz, testfuncq, droplab, lval);
        } else if (hits) {
            dropout(k, testfuncz, testfuncq, droplab, lval);
            // TODO: Change to a carry?
            vconst(endval);
            jumpr(endlab = getlabel());
            postlabel(droplab);
            vconst(dropval);
            postlabel(endlab);
            lval->val_type = KIND_INT;
            lval->ltype = type_int;
            lval->indirect_kind = KIND_NONE;
            lval->ptr_type = lval->is_const = 0;
            lval->wide_lit = 0;
            lval->wide_conv = 0;
            lval->wide_elem = 0;
            lval->const_val = 0;
            lval->binop = dummy;
            if (all_const) {
                /* Every operand folded, so the whole || or && chain is an
                   integer constant. The stage that holds the branch code is
                   discarded by plnge1(). */
                lval->is_const = 1;
                lval->const_val = const_result;
                lval->hex_valid = 0;
                lval->int_const_valid = 1;
                lval->int_const_val = (uint64_t)const_result;
            }
            c_uchar_cast = saved_uchar;
            c_trunc_uchar = saved_tr;
            return (0);
        } else {
            c_uchar_cast = saved_uchar;
            c_trunc_uchar = saved_tr;
            return k;
        }
    }
}

void load_constant(LVALUE *lval)
{
    /* A _Bool holds 0 or 1. Callers that mean that destination set ltype. */
    if (lval->ltype && lval->ltype->isbool)
        lval->const_val = fold_bool_const(lval->const_val, &lval->int_const_val,
                                          lval->int_const_valid, NULL);
    if (lval->val_type == KIND_LONGLONG) {
        if (lval->int_const_valid)
            vllongconst_exact(lval->int_const_val);
        else
            vllongconst(lval->const_val);
    } else if (lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR) {
        if (lval->int_const_valid)
            vlongconst_exact((uint32_t)lval->int_const_val);
        else
            vlongconst(lval->const_val);
    } else if (kind_is_floating(lval->val_type) ){
        /* An integer-valued shortcut would drop bits past the host double. */
        if (lval->hex_valid)
            load_double_into_fa(lval);
        else
            gen_load_constant_as_float(lval->const_val, lval->val_type, 0);
    } else if (kind_is_fixed(lval->val_type) ) {
        load_fixed(lval);
    } else {
        vconst(lval->const_val);
    }
}

/*
 * test for early dropout from || or && evaluations
 */
void dropout(int k, void (*testfuncz)(LVALUE* lval, int label), void (*testfuncq)(int label), int exit1, LVALUE* lval)
{
    if (k)
        rvalue(lval);
    else if (lval->is_const) {
        if ( lval->const_val && testfuncz == eq0 ) {
            gen_jp_label(exit1,1);
            return;
        } else if ( lval->const_val == 0 && testfuncz == testjump) {
            gen_jp_label(exit1,1);
            return;
        } 
        load_constant(lval);
    }
    if (check_lastop_was_testjump(lval) || lval->binop == dummy) {
        if (lval->binop == dummy) {
            lval->val_type = KIND_INT;
            lval->ltype = type_int;      
        }
        (*testfuncz)(lval, exit1); /* test zero jump */
    } else {
        (*testfuncq)(exit1); /* carry jump */
    }
}

/*
 * unary plunge to lower level
 */
int plnge1(int (*heir)(LVALUE* lval), LVALUE* lval)
{
    char *before, *start;
    int k;

    setstage(&before, &start);
    k = (*heir)(lval);
    if (lval->is_const) {
        /* constant, load it later */
        clearstage(before, 0);
    }
    return (k);
}


int operator_is_comparison(void (*oper)(LVALUE *lval)) 
{
    if ( oper == zeq || oper == zne || oper == zle || oper == zlt || oper == zge || oper == zgt ) {
        return 1;
    }
    return 0;
}

int operator_is_commutative(void (*oper)(LVALUE *lval))
{
    if ( oper == zeq || oper == zne || oper == zadd || oper == mult || oper == zand || oper == zor || oper == zxor ) 
        return 1;
    return 0;
}

/* Fold integer constants without passing their bits through zdouble.  On
 * hosts where long double is only double, doing so loses the low bits of a
 * long long before code generation gets a chance to see them. */
static uint64_t integer_bits(const LVALUE *value)
{
    unsigned bits = value->ltype && value->ltype->size > 0
                  ? (unsigned)value->ltype->size * 8 : 64;
    uint64_t mask = bits >= 64 ? UINT64_MAX : (UINT64_C(1) << bits) - 1;
    return value->int_const_val & mask;
}

static int64_t integer_signed_value(const LVALUE *value)
{
    uint64_t bits = integer_bits(value);
    unsigned width = value->ltype && value->ltype->size > 0
                   ? (unsigned)value->ltype->size * 8 : 64;

    if (value->ltype && value->ltype->isunsigned)
        return (int64_t)bits;
    if (width < 64 && (bits & (UINT64_C(1) << (width - 1))))
        bits |= UINT64_MAX << width;
    return (int64_t)bits;
}

static int integer_constant_needs_exact(const LVALUE *value)
{
    const int64_t exact_limit = INT64_C(9007199254740991); /* 2^53 - 1 */
    uint64_t bits = integer_bits(value);

    if (value->ltype && value->ltype->isunsigned)
        return bits > (uint64_t)exact_limit;

    return integer_signed_value(value) > exact_limit
        || integer_signed_value(value) < -exact_limit;
}

/* Integer promotions. char becomes signed int: a 16-bit int represents
   every 8-bit value. short is the same width as int on this target.
   An unsigned bit-field narrower than int also fits in signed int.
   A 16-bit unsigned field does not, so it stays unsigned. */
static void promoted_integer(const Type *type, int *width, int *is_unsigned)
{
    Kind kind = type ? type->kind : KIND_INT;
    int narrow_field = type && type->bit_size > 0 && type->bit_size < 16;

    if (kind == KIND_LONGLONG) {
        *width = 64;
        *is_unsigned = type->isunsigned;
    } else if (kind == KIND_LONG) {
        *width = 32;
        *is_unsigned = type->isunsigned;
    } else if ((kind == KIND_INT || kind == KIND_SHORT) && type && type->isunsigned
               && !narrow_field) {
        *width = 16;
        *is_unsigned = 1;
    } else {
        *width = 16;
        *is_unsigned = 0;
    }
}

/* Constant folding that still looks at the raw unsigned flag. A narrow
   unsigned bit-field promotes to signed int, so it must not take the
   unsigned calculator. Other unsigned types are unchanged. */
static int fold_as_unsigned(const Type *type)
{
    if (!type || !type->isunsigned)
        return 0;
    if (type->bit_size > 0 && type->bit_size < 16
        && (type->kind == KIND_INT || type->kind == KIND_SHORT))
        return 0;
    return 1;
}

/* Usual arithmetic conversions. A wider signed type on this target can
   represent every value of a narrower unsigned type, so the wider signed
   type wins. `(-1L) / 0x8000` is a signed long division. */
void common_integer(const Type *a, const Type *b, int *width, int *is_unsigned)
{
    int wa, ua, wb, ub;

    promoted_integer(a, &wa, &ua);
    promoted_integer(b, &wb, &ub);
    if (wa == wb) {
        *width = wa;
        *is_unsigned = ua || ub;
    } else if (wa > wb) {
        *width = wa;
        *is_unsigned = ua;
    } else {
        *width = wb;
        *is_unsigned = ub;
    }
}

/* Pointers are not usual arithmetic conversions. */
static int integer_operand(LVALUE *v)
{
    if (!v || !v->ltype || v->ptr_type)
        return 0;
    if (v->val_type == KIND_CPTR || v->val_type == KIND_PTR)
        return 0;
    if (ispointer(v->ltype))
        return 0;
    return kind_is_integer(v->ltype->kind) || kind_is_integer(v->val_type);
}

/* Usual arithmetic conversions. The result is at least an int. */
void set_common_integer(LVALUE *dest, const Type *a, const Type *b)
{
    int width, uns;

    if (!dest || !a || !b)
        return;
    common_integer(a, b, &width, &uns);
    if (width >= 64) {
        dest->val_type = KIND_LONGLONG;
        dest->ltype = uns ? type_ulonglong : type_longlong;
    } else if (width >= 32) {
        dest->val_type = KIND_LONG;
        dest->ltype = uns ? type_ulong : type_long;
    } else {
        dest->val_type = KIND_INT;
        dest->ltype = uns ? type_uint : type_int;
    }
}

/* Both factors are unsigned chars. Each value is 0..255, so the
   promoted int product is an unsigned 8x8. */
static int unsigned_char_factors(const Type *a, const Type *b)
{
    return a && b && a->kind == KIND_CHAR && b->kind == KIND_CHAR
        && a->isunsigned && b->isunsigned;
}

/* Hardware 8x8 leaves the product in HL. Other CPUs stay on l_mult. */
static int hardware_uchar_multiply(void)
{
    return c_cpu == CPU_Z180 || IS_EZ80() || IS_KC160() || IS_Z80N();
}

/* A promoted char still occupies the low byte, with the high byte already
   extended. Comparing that byte with a constant inside the char's range is
   the same result as the int comparison, and it stays a byte test. */
static int promoted_char_holds(int is_unsigned, int64_t value)
{
    if (is_unsigned)
        return value >= 0 && value <= 255;
    return value >= -128 && value <= 127;
}

/* Two unsigned chars promote to zero-extended ints, so the low byte of
   ^, | or & is the whole 16-bit result and the high byte stays zero.
   Rabbit 4000/6000 rewrite `call l_xor` and friends to a native 16-bit op,
   so the byte sequence would only be larger there. */
static int byte_bitwise_narrow(void)
{
    return !(c_cpu & (CPU_R4K | CPU_R6K));
}

static void retag_char_compare(LVALUE *lval, int is_unsigned)
{
    lval->val_type = KIND_CHAR;
    lval->ltype = is_unsigned ? type_uchar : type_char;
}

/* C90 6.3.7: a shift's type is the promoted left operand. An unsigned
   count must not make it logical. If the value was widened to match a
   constant count, asr_const still shifts it in place, so the result
   returns to the left width. */
static void restore_shift_result(LVALUE *lval, const LVALUE *count, Type *left)
{
    int promoted, puns, current;
    int count_const;

    if (!lval || !left || lval->ptr_type || ispointer(left))
        return;
    if (lval->val_type == KIND_CPTR)
        return;
    promoted_integer(left, &promoted, &puns);
    if (lval->val_type == KIND_LONGLONG)
        current = 64;
    else if (lval->val_type == KIND_LONG)
        current = 32;
    else
        current = 16;
    count_const = count && count->is_const
        && !(count->int_const_valid && count->val_type == KIND_LONGLONG
             && integer_constant_needs_exact(count));
    if (current != promoted && !count_const)
        return;
    if (promoted >= 64) {
        lval->val_type = KIND_LONGLONG;
        lval->ltype = puns ? type_ulonglong : type_longlong;
    } else if (promoted >= 32) {
        lval->val_type = KIND_LONG;
        lval->ltype = puns ? type_ulong : type_long;
    } else {
        lval->val_type = KIND_INT;
        lval->ltype = puns ? type_uint : type_int;
    }
}

static uint64_t unsigned_low(int64_t value, int width)
{
    if (width >= 64)
        return (uint64_t)value;
    return (uint64_t)value & ((UINT64_C(1) << width) - 1);
}

static int64_t signed_low(int64_t value, int width)
{
    uint64_t bits;

    if (width >= 64)
        return value;
    bits = unsigned_low(value, width);
    if (bits & (UINT64_C(1) << (width - 1)))
        bits |= UINT64_MAX << width;
    return (int64_t)bits;
}

static void set_folded_integer_type(LVALUE *left, int width, int is_unsigned)
{
    if (width >= 64) {
        left->val_type = KIND_LONGLONG;
        left->ltype = is_unsigned ? type_ulonglong : type_longlong;
    } else if (width >= 32) {
        left->val_type = KIND_LONG;
        left->ltype = is_unsigned ? type_ulong : type_long;
    } else {
        left->val_type = KIND_INT;
        left->ltype = is_unsigned ? type_uint : type_int;
    }
}

/* The non-constant path rewrites a long partner to long or unsigned long
   before this fold, then discards that code when both sides are constant.
   The fold has to see the types from before that rewrite, or
   `(-1L) / 0x8000` becomes an unsigned long division. */
struct fold_types {
    int saved;
    Type *ltype;
    Type *rtype;
    Kind lkind;
    Kind rkind;
};

static void save_integer_fold_types(const LVALUE *left, const LVALUE *right,
                                    struct fold_types *saved)
{
    saved->saved = 0;
    if (!left->is_const || !right->is_const || !left->int_const_valid || !right->int_const_valid)
        return;
    if (!left->ltype || !right->ltype)
        return;
    if (!kind_is_integer(left->ltype->kind) || !kind_is_integer(right->ltype->kind))
        return;
    saved->saved = 1;
    saved->ltype = left->ltype;
    saved->rtype = right->ltype;
    saved->lkind = left->val_type;
    saved->rkind = right->val_type;
}

static void restore_integer_fold_types(LVALUE *left, LVALUE *right,
                                       const struct fold_types *saved)
{
    if (!saved->saved)
        return;
    left->ltype = saved->ltype;
    left->val_type = saved->lkind;
    right->ltype = saved->rtype;
    right->val_type = saved->rkind;
}

static int fold_integer_exact(LVALUE *left, LVALUE *right,
                              void (*oper)(LVALUE *), uint64_t *result)
{
    int both_int = left->ltype && right->ltype
                && kind_is_integer(left->ltype->kind)
                && kind_is_integer(right->ltype->kind);

    if (!both_int) {
        /* Pointer sums keep the left type and the address bits. */
        uint64_t l = integer_bits(left);
        uint64_t r = integer_bits(right);
        int unsigned_op = left->ltype->isunsigned || right->ltype->isunsigned;
        int64_t sl = integer_signed_value(left);
        int64_t sr = integer_signed_value(right);

        if (oper == zadd) *result = l + r;
        else if (oper == zsub) *result = l - r;
        else if (oper == mult) *result = l * r;
        else if (oper == zand) *result = l & r;
        else if (oper == zor)  *result = l | r;
        else if (oper == zxor) *result = l ^ r;
        else if (oper == asl)  *result = l << (unsigned)r;
        else if (oper == asr) {
            if (unsigned_op) *result = l >> (unsigned)r;
            else *result = (uint64_t)(sl >> (unsigned)r);
        } else if (oper == zdiv) {
            if (r == 0) return 0;
            *result = unsigned_op ? l / r : signed_div_mod(0, sl, sr);
        } else if (oper == zmod) {
            if (r == 0) return 0;
            *result = unsigned_op ? l % r : signed_div_mod(1, sl, sr);
        } else if (oper == zeq) *result = (l == r);
        else if (oper == zne) *result = (l != r);
        else if (oper == zlt) *result = unsigned_op ? (l < r) : (sl < sr);
        else if (oper == zle) *result = unsigned_op ? (l <= r) : (sl <= sr);
        else if (oper == zgt) *result = unsigned_op ? (l > r) : (sl > sr);
        else if (oper == zge) *result = unsigned_op ? (l >= r) : (sl >= sr);
        else return 0;
        /* A comparison result is an int. A pointer difference is a signed
           element count. A pointer sum keeps its type. Masking a difference
           to the pointer width loses the sign before scale_ptr_diff divides.
           (int *)0 - (int *)10 is -5, not 32763. */
        if (operator_is_comparison(oper) || oper == zsub)
            set_folded_integer_type(left, 16, 0);
        return 1;
    }

    /* Convert both operands to the common type, then operate.
       `(-1) / 2u` is 32767. `(unsigned char)200 / (signed char)-2` is -100.
       A shift uses the promoted left operand only, so `(16384 * 2) >> 1u`
       stays an arithmetic shift. */
    int shift = oper == asl || oper == asr;
    int width, uns;
    int64_t sl = integer_signed_value(left);
    int64_t sr = integer_signed_value(right);
    uint64_t l, r;

    if (shift)
        promoted_integer(left->ltype, &width, &uns);
    else
        common_integer(left->ltype, right->ltype, &width, &uns);

    l = uns ? unsigned_low(sl, width) : (uint64_t)signed_low(sl, width);
    r = shift ? 0 : (uns ? unsigned_low(sr, width) : (uint64_t)signed_low(sr, width));

    if ((oper == zdiv || oper == zmod) && r == 0)
        return 0;

    if (oper == zadd) *result = l + r;
    else if (oper == zsub) *result = l - r;
    else if (oper == mult) *result = l * r;
    else if (oper == zand) *result = l & r;
    else if (oper == zor)  *result = l | r;
    else if (oper == zxor) *result = l ^ r;
    else if (oper == asl || oper == asr) {
        /* A host shift masks the count to 6 bits. The runtime shifts a
           count at or above the width out of the value: 0, or -1 when
           a signed right shift sign-fills. */
        if (sr >= 0 && (uint64_t)sr >= (uint64_t)width) {
            if (oper == asr && !uns && ((l >> (width - 1)) & 1))
                *result = UINT64_MAX;
            else
                *result = 0;
        } else if (oper == asl)
            *result = l << (unsigned)sr;
        else if (uns)
            *result = l >> (unsigned)sr;
        else
            *result = (uint64_t)((int64_t)l >> (unsigned)sr);
    } else if (oper == zdiv) *result = uns ? l / r : signed_div_mod(0, (int64_t)l, (int64_t)r);
    else if (oper == zmod) *result = uns ? l % r : signed_div_mod(1, (int64_t)l, (int64_t)r);
    else if (oper == zeq) *result = (l == r);
    else if (oper == zne) *result = (l != r);
    else if (oper == zlt) *result = uns ? (l < r) : ((int64_t)l < (int64_t)r);
    else if (oper == zle) *result = uns ? (l <= r) : ((int64_t)l <= (int64_t)r);
    else if (oper == zgt) *result = uns ? (l > r) : ((int64_t)l > (int64_t)r);
    else if (oper == zge) *result = uns ? (l >= r) : ((int64_t)l >= (int64_t)r);
    else return 0;

    if (operator_is_comparison(oper))
        set_folded_integer_type(left, 16, 0);
    else
        set_folded_integer_type(left, width, uns);
    return 1;
}

/* A constant pointer difference is reloaded from the folded value.
   zdiv_const only emits the scale, so divide the value here.
   A runtime difference is a signed element count. Pointer types are
   unsigned, and an unsigned shift turns `p - (p + 5)` into 32763.
   The register width stays. Only the divide sees a signed type. */
static void scale_ptr_diff(LVALUE *lval, int scale)
{
    Type *saved;

    if (scale <= 1)
        return;
    if (lval->is_const) {
        if (lval->int_const_valid)
            lval->int_const_val = (uint64_t)((int64_t)lval->int_const_val / scale);
        lval->const_val /= scale;
        lval->hex_valid = 0;
        return;
    }
    saved = lval->ltype;
    if (lval->val_type == KIND_CPTR || lval->val_type == KIND_LONG
        || lval->val_type == KIND_ACCUM32)
        lval->ltype = type_long;
    else
        lval->ltype = type_int;
    zdiv_const(lval, scale);
    lval->ltype = saved;
}

static void set_exact_integer_result(LVALUE *left, uint64_t value)
{
    unsigned bits;

    left->hex_valid = 0;
    left->int_const_val = value;
    left->int_const_valid = 1;
    if (left->ltype && kind_is_integer(left->ltype->kind)) {
        NormaliseIntegerConstant(left);
        return;
    }
    /* A near pointer is loaded from const_val. NormaliseIntegerConstant
       ignores a non-integer, so a pointer sum would keep the old address.
       `(unsigned char *)56469 + 3` is 56472. */
    bits = left->ltype && left->ltype->size > 0
         ? (unsigned)left->ltype->size * 8 : 64;
    if (bits < 64)
        value &= (UINT64_C(1) << bits) - 1;
    left->int_const_val = value;
    left->const_val = (zdouble)value;
}


/*
 * (x << 1) ^ (((x >> 7) & 1) * C) on an 8-bit lvalue, when the high
 * byte is dead. C is whatever integer constant is written there.
 * The carry out of add a,a is bit 7. A cast, an unsigned-char return,
 * or a plain unsigned-char store discards the high byte the 16-bit
 * shift would have kept. Any other shape leaves the ordinary ladder.
 */
#define SX_MAX 48

static int sx_sp(int i)
{
    while (line[i] == ' ' || line[i] == '\t')
        i++;
    return i;
}

static int sx_hex(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

/* Integer suffix glued to the digits. A float or fixed marker is not
   this pattern; leave it for the ordinary parser. */
static int sx_suffix(int *ip)
{
    int i = *ip;

    if (line[i] == 'u' || line[i] == 'U') {
        i++;
        if (line[i] == 'l' || line[i] == 'L') {
            i++;
            if (line[i] == line[i - 1])
                i++;
        }
    } else if (line[i] == 'l' || line[i] == 'L') {
        char c = line[i];

        i++;
        if (line[i] == c)
            i++;
        if (line[i] == 'u' || line[i] == 'U')
            i++;
    } else if (line[i] == 's' || line[i] == 'S')
        i++;
    if (line[i] == 'f' || line[i] == 'F' || line[i] == 'k' || line[i] == '.')
        return -1;
    *ip = i;
    return 0;
}

/* One integer literal, the same bases number() accepts. No leading
   minus: that is a unary operator outside the literal. One leading
   plus is the sign number() itself consumes. */
static int sx_lit(int i, int64_t *val)
{
    uint64_t mag = 0;
    int digits = 0;

    i = sx_sp(i);
    if (line[i] == '+') {
        i = sx_sp(i + 1);
        if (line[i] == '+' || line[i] == '-')
            return -1;
    }
    if (line[i] == '-')
        return -1;
    if (line[i] == '0' && (line[i + 1] == 'x' || line[i + 1] == 'X')) {
        int h;

        if (sx_hex(line[i + 2]) < 0)
            return -1;
        i += 2;
        while ((h = sx_hex(line[i])) >= 0) {
            mag = mag * 16u + (unsigned)h;
            digits++;
            i++;
        }
    } else if (line[i] == '0' && (line[i + 1] == 'b' || line[i + 1] == 'B')
               && (line[i + 2] == '0' || line[i + 2] == '1')) {
        i += 2;
        while (line[i] == '0' || line[i] == '1') {
            mag = mag * 2u + (unsigned)(line[i] - '0');
            digits++;
            i++;
        }
    } else if (line[i] == '0' && isdigit((unsigned char)line[i + 1])) {
        int j = i + 1;
        int bad = 0;

        while (isdigit((unsigned char)line[j])) {
            if (line[j] >= '8')
                bad = 1;
            j++;
        }
        if (bad) {
            while (isdigit((unsigned char)line[i])) {
                mag = mag * 10u + (unsigned)(line[i] - '0');
                digits++;
                i++;
            }
        } else {
            digits++;
            i++;
            while (isdigit((unsigned char)line[i])) {
                mag = mag * 8u + (unsigned)(line[i] - '0');
                digits++;
                i++;
            }
        }
    } else if (isdigit((unsigned char)line[i])) {
        while (isdigit((unsigned char)line[i])) {
            mag = mag * 10u + (unsigned)(line[i] - '0');
            digits++;
            i++;
        }
    } else
        return -1;
    if (!digits)
        return -1;
    if (line[i] == '.' || line[i] == 'f' || line[i] == 'F' || line[i] == 'k')
        return -1;
    if (sx_suffix(&i) < 0)
        return -1;
    if (isalnum((unsigned char)line[i]) || line[i] == '_' || line[i] == '$')
        return -1;
    *val = (int64_t)mag;
    return i;
}

/* heir8's count: + and - over * / %, parentheses, and one leading
   sign. A name, a cast, or a postfix is not this constant. */
static int sx_sum(int i, int64_t *val, int depth);

static int sx_primary(int i, int64_t *val, int depth)
{
    int n;

    if (depth > SX_MAX)
        return -1;
    i = sx_sp(i);
    if (line[i] == '(') {
        n = sx_sum(i + 1, val, depth + 1);
        if (n < 0)
            return -1;
        n = sx_sp(n);
        if (line[n] != ')')
            return -1;
        n++;
    } else {
        n = sx_lit(i, val);
        if (n < 0)
            return -1;
    }
    n = sx_sp(n);
    if (line[n] == '+' && line[n + 1] == '+')
        return -1;
    if (line[n] == '-' && line[n + 1] == '-')
        return -1;
    if (line[n] == '[' || line[n] == '(' || line[n] == '.')
        return -1;
    if (line[n] == '-' && line[n + 1] == '>')
        return -1;
    return n;
}

static int sx_unary(int i, int64_t *val, int depth)
{
    int n;

    if (depth > SX_MAX)
        return -1;
    i = sx_sp(i);
    if (line[i] == '+' && line[i + 1] != '+' && line[i + 1] != '=')
        return sx_unary(i + 1, val, depth + 1);
    if (line[i] == '-' && line[i + 1] != '-' && line[i + 1] != '=' && line[i + 1] != '>') {
        n = sx_unary(i + 1, val, depth + 1);
        if (n < 0)
            return -1;
        *val = (int64_t)(0 - (uint64_t)*val);
        return n;
    }
    return sx_primary(i, val, depth + 1);
}

static int sx_product(int i, int64_t *val, int depth)
{
    int64_t v;
    int64_t r;
    int n;

    if (depth > SX_MAX)
        return -1;
    n = sx_unary(i, &v, depth + 1);
    if (n < 0)
        return -1;
    for (;;) {
        int m = sx_sp(n);
        char op = line[m];

        if ((op != '*' && op != '/' && op != '%') || line[m + 1] == '=')
            break;
        n = sx_unary(m + 1, &r, depth + 1);
        if (n < 0)
            return -1;
        if (op == '*')
            v = (int64_t)((uint64_t)v * (uint64_t)r);
        else if (r == 0 || (v == INT64_MIN && r == -1))
            return -1;
        else if (op == '/')
            v = v / r;
        else
            v = v % r;
    }
    *val = v;
    return n;
}

static int sx_sum(int i, int64_t *val, int depth)
{
    int64_t v;
    int64_t r;
    int n;

    if (depth > SX_MAX)
        return -1;
    n = sx_product(i, &v, depth + 1);
    if (n < 0)
        return -1;
    for (;;) {
        int m = sx_sp(n);
        char op = line[m];

        if (op == '+' && line[m + 1] != '+' && line[m + 1] != '=') {
            n = sx_product(m + 1, &r, depth + 1);
            if (n < 0)
                return -1;
            v = (int64_t)((uint64_t)v + (uint64_t)r);
            continue;
        }
        if (op == '-' && line[m + 1] != '-' && line[m + 1] != '=' && line[m + 1] != '>') {
            n = sx_product(m + 1, &r, depth + 1);
            if (n < 0)
                return -1;
            v = (int64_t)((uint64_t)v - (uint64_t)r);
            continue;
        }
        break;
    }
    *val = v;
    return n;
}

int uchar_shift_const(int64_t *v)
{
    int n;

    if (!v)
        return 0;
    if (line[lptr] != '<' || line[lptr + 1] != '<' || line[lptr + 2] == '=')
        return 0;
    /* The count is the whole heir8 expression, not the leading digit. */
    n = sx_sum(lptr + 2, v, 0);
    if (n >= 0)
        return 1;
    /* A cast or a parenthesised ternary is outside this parser.
       A bare name is left for the real parse, so the fold does not
       declare it. */
    n = sx_sp(lptr + 2);
    if (line[n] != '(')
        return 0;
    return fold_heir8_const(v);
}

/* No call, assignment, or increment. A grouping parenthesis does not
   hide a call: a '(' after a name, ')' or ']' is still a call.
   Index arithmetic is fine. */
static int sx_pure(int lo, int hi)
{
    int n = 0;
    int i;
    int depth = 0;
    char prev = 0;

    if (lo < 0 || hi < lo)
        return 0;
    for (i = lo; i < hi; i++) {
        char c = line[i];

        if (c == ' ' || c == '\t')
            continue;
        if (c == 0)
            return 0;
        if (++n > 160)
            return 0;
        if (c == '(') {
            if (an(prev) || prev == ')' || prev == ']')
                return 0;
            depth++;
            prev = c;
            continue;
        }
        if (c == ')') {
            if (depth == 0)
                return 0;
            depth--;
            prev = c;
            continue;
        }
        if (c == '=' || c == '?' || c == ',' || c == '\'' || c == '"')
            return 0;
        if (c == '+' && line[i + 1] == '+')
            return 0;
        if (c == '-' && line[i + 1] == '-')
            return 0;
        prev = c;
    }
    return depth == 0 && n > 0;
}

/* A named volatile object in the operand. A member, an index, or a
   pointer loaded while the lvalue was parsed is vol_read. */
static int sx_volatile_span(int lo, int hi)
{
    int i;

    if (lo < 0 || hi < lo)
        return 1;
    for (i = lo; i < hi; i++) {
        char name[NAMESIZE];
        int n = 0;
        int at;
        SYMBOL *p;

        if (!alpha(line[i]) || (i > lo && an(line[i - 1])))
            continue;
        at = i;
        while (at < hi && an(line[at]) && n < NAMESIZE - 1)
            name[n++] = line[at++];
        if (at < hi && an(line[at]))
            continue;
        name[n] = 0;
        i = at - 1;
        p = findloc(name);
        if (!p)
            p = findstc(name);
        if (!p)
            p = findglb(name);
        if (p && p->ctype && p->ident != ID_MACRO && p->storage != TYPDEF
            && p->ctype->isvolatile)
            return 1;
    }
    return 0;
}

static int sx_byte_lvalue(const LVALUE *v, int lo, int hi)
{
    if (!v || !v->ltype || v->is_const || v->cast_type || v->ptr_type)
        return 0;
    if (v->val_type != KIND_CHAR || v->ltype->kind != KIND_CHAR)
        return 0;
    if (v->ltype->bit_size || v->ltype->isvolatile || ispointer(v->ltype))
        return 0;
    if (v->flags & FARACC)
        return 0;
    if (v->symbol && v->symbol->ctype && v->symbol->ctype->isvolatile)
        return 0;
    if (v->symbol && (v->symbol->type == KIND_PORT8 || v->symbol->type == KIND_PORT16))
        return 0;
    /* The final byte is not volatile. A volatile member, pointer, or
       index was loaded to form it. The source reads that object twice. */
    if (v->vol_read)
        return 0;
    if (sx_volatile_span(lo, hi))
        return 0;
    return sx_pure(lo, hi);
}

static int sx_cast_closes(int i)
{
    int depth;

    if (!c_uchar_cast || call_nest != c_uchar_cast_call)
        return 0;
    depth = paren_nest;
    if (depth <= c_uchar_cast_paren)
        return 0;
    while (depth > c_uchar_cast_paren) {
        i = sx_sp(i);
        if (line[i] != ')')
            return 0;
        depth--;
        i++;
        i = sx_sp(i);
        if (line[i] == '+' && line[i + 1] == '+')
            return 0;
        if (line[i] == '-' && line[i + 1] == '-')
            return 0;
        if (line[i] == '[' || line[i] == '(' || line[i] == '.')
            return 0;
        if (line[i] == '-' && line[i + 1] == '>')
            return 0;
        if (depth > c_uchar_cast_paren && line[i] != ')')
            return 0;
    }
    return 1;
}

static int sx_trunc_closes(int i)
{
    int depth;

    if (!c_trunc_uchar || call_nest != c_trunc_uchar_call)
        return 0;
    depth = paren_nest;
    if (depth < c_trunc_uchar_paren)
        return 0;
    while (depth > c_trunc_uchar_paren) {
        i = sx_sp(i);
        if (line[i] != ')')
            return 0;
        depth--;
        i++;
        i = sx_sp(i);
        if (line[i] == '+' && line[i + 1] == '+')
            return 0;
        if (line[i] == '-' && line[i + 1] == '-')
            return 0;
        if (line[i] == '[' || line[i] == '(' || line[i] == '.')
            return 0;
        if (line[i] == '-' && line[i + 1] == '>')
            return 0;
    }
    i = sx_sp(i);
    /* `}` ends a brace initialiser. A non-uchar leaf clears the flag
       before its expression is parsed, so an int member stays wide. */
    return line[i] == 0 || line[i] == ';' || line[i] == ',' || line[i] == '}';
}

static void sx_emit(int64_t c)
{
    int low = (int)((uint64_t)c & 0xffu);

    ol("ld\ta,l");
    ol("add\ta,a");
    if (low != 0) {
        int lab = getlabel();

        opjumpr("nc,", lab);
        ot("xor\t");
        outdec(low);
        nl();
        postlabel(lab);
    }
    ol("ld\tl,a");
    ol("ld\th,0");
}

/* n adds, carry discarded. The shift is the whole truncated value. */
static void sx_emit_adds(int n)
{
    int i;

    ol("ld\ta,l");
    for (i = 0; i < n; i++)
        ol("add\ta,a");
    ol("ld\tl,a");
    ol("ld\th,0");
}

/* One reduction step. Identity constants compare by spelling, so 1 and
   0x1 stay different operands. The skeleton below compares the value. */
#define SX_EV_MAX   192
#define SX_EV_POISON 1
#define SX_EV_IDENT  2
#define SX_EV_CONST  3
#define SX_EV_UNARY  4
#define SX_EV_BIN    5
#define SX_EV_INDEX  6
#define SX_EV_DOT    7
#define SX_EV_ARROW  8

struct sx_ev {
    unsigned char kind;
    unsigned char op;
    int at; /* source column of a constant; -1 otherwise */
    int64_t val;
    char text[NAMESIZE];
};

struct sx_cand {
    int on;
    int bare;
    LVALUE src;
    char *load;
    char *after;
    int zload;
    int zafter;
    int line;
    int ev_n;
    struct sx_ev ev[SX_EV_MAX];
};

/* Parser state the real right-hand parse can touch.
   On a hit, restore only the rows marked restore, and do it before
   rvalue and sx_emit so the short form's label number matches a take
   that never parsed this side. On a miss the parse is the ordinary
   one: restore nothing.
   lptr       keep. It is the right-hand start, then the parser's end.
   lineno     decline if a new line was read. The old scan was one line.
   Zsp        not restored from here. A hit sets Zsp from cand.zload.
   paren_nest decline if the side did not balance.
   call_nest  decline if the side did not balance.
   errcnt     A warning does not change it. A non-fatal error raised
              while the parse is speculative is counted when its line
              is printed, not when it is stored. A miss prints every
              held line and counts those errors once. A hit drops the
              repeated operand, so those errors are not counted, and
              prints the skeleton literals (the shift count, the mask
              and the multiplier). That is the count the old take left.
              A hold that cannot store the next line declines. While
              the start line is still in the buffer, every snapshot
              row is restored and the ordinary parse prints each
              diagnostic once, in source order. A fatal error, the
              error ceiling, and end of file are raised by that
              ordinary parse, so nothing held is left unprinted. When
              the start line is already gone, the held lines are
              printed in order and later diagnostics print as raised.
   nxtlab     restore. On a hit the only getlabel() calls are the
              bigconst elements freed below. &&, ||, ?: and calls
              poison, so a hit cannot have taken those labels.
   litptr     restore. storeq only appends, and a string poisons, so a
              hit abandons no live literal. Bytes below litptr are not
              written.
   gltptr     restore. stowlit only appends on this path. A string or a
              float poisons. Initialiser rewinds of gltptr are not this
              skeleton.
   litlab     restore. It is set once per function. The parse does not
              move it.
   bigconst_queue
              restore on a hit. The mark keeps the element count, the
              tail pointer and every written flag. Appended elements
              are freed and the tail next pointer is cleared. An empty
              queue's head is cleared. A miss keeps the queue.
              fold_heir8_const does not do this. Its discarded count
              already leaks on the parent, and closing that leak would
              change the parent's output.
   c_vol_loads decline if a volatile load ran. The wide code stays.
   eof        decline.
   unary_nest decline.
   c_trunc_*  decline if any of the three differ. The close test reads
              the pre-parse flags, which are the globals when they match.
   c_uchar_cast* same as the trunc flags.
   c_shiftxor_hold restore. A call argument must stay wide on the replay.
   c_skip_uchar_extend / c_skipped_uchar_extend restore.
   c_fold_hold restore. The right-hand side is not a discarded count.
   c_addroff_term restore.
   spec_quiet restore.
   spec_errs  decline. A suppressed diagnostic is not undone by rewinding
              the stage.
   buffer_fps_num decline. Restoring the count would not undo bytes
              already written to those files.
   need_floatpack restore. A discarded float must not pull the library.
   locptr     decline. Do not drop a symbol the side declared.
   glbcnt     decline, for the same reason.
   line[]     not copied. A new line advances lineno, and that declines.
   c_fold_hold also suppresses events: the count fold parses and throws
   the code away, and those events are not part of the operand. */
struct sx_snap {
    int lptr;
    int lineno;
    int zsp;
    int paren;
    int call;
    int errcnt;
    int nxtlab;
    int litptr;
    int gltptr;
    int litlab;
    int vol;
    int eof;
    int unary;
    int tr;
    int tr_p;
    int tr_c;
    int cast;
    int cast_p;
    int cast_c;
    int hold;
    int skip;
    int skipped;
    int fold;
    int addroff;
    int squiet;
    int serrs;
    int fps;
    int floatpack;
    SYMBOL *locptr;
    int glbcnt;
    struct bigconst_mark bq;
};

static int sx_depth;
static int sx_ev_n;
static int sx_ovf;
static struct sx_ev sx_evs[SX_EV_MAX];
static struct sx_cand sx_note;

/* Source columns of the skeleton literals accepted by the last match.
   The shift count, the optional mask and the optional multiplier. */
static int sx_span_n;
static int sx_span_at[3];
static int sx_span_len[3];

/* Diagnostics raised while sx_spec_arm is set are stored, not printed.
   Nested right-hand parses share this buffer. Each parse owns
   [mark, end). Each level keeps its own start line. A same-line
   overflow replays that level. A moved line prints every level. */
#define SX_DIAG_MAX  128
#define SX_DIAG_TEXT 1024
static int sx_spec_arm;
static int sx_diag_n;
/* Set when this speculation cannot store the next line. The match
   declines and the ordinary parse prints the diagnostics. */
static int sx_diag_ovf;
/* This level's start line. A later line cannot be parsed again. */
static int sx_diag_line0;
static int sx_diag_eof0;
/* The line buffer has moved and the hold cannot keep order by
   reparsing. Print the rest as they are raised, and decline. */
static int sx_diag_live;
static int sx_diag_force;
static struct sx_diag {
    int col;
    int err;
    char text[SX_DIAG_TEXT];
} sx_diag[SX_DIAG_MAX];

/* One speculative level. A same-line overflow longjmps here and the
   ordinary parse of that level runs. The frame is global so the
   landing pad does not read a clobbered local. 16 covers nested xor. */
#define SX_REPLAY_MAX 16
struct sx_rep {
    jmp_buf jmp;
    int spec_arm0;
    int depth0;
    int diag_mark;
    int ovf0;
    int line0;
    int eof0;
    int live;
    int force;
    struct sx_snap snap;
    char *stage_at;
    int stk_at;
    int ev_ovf;
    int ev_base;
    LVALUE *lval;
    LVALUE *lval2;
    LVALUE keep;
    int (*heir)(LVALUE *lval);
    void (*oper)(LVALUE *lval);
    void (*doper)(LVALUE *lval);
    void (*constoper)(LVALUE *lval, int64_t constval);
    int (*dconstoper)(LVALUE *lval, double constval, int isrhs);
};
static struct sx_rep sx_replay_stk[SX_REPLAY_MAX];
static int sx_replay_sp;
static int sx_replay_now;

static void sx_span_add(const struct sx_ev *ev)
{
    int n;

    if (sx_span_n >= 3 || ev->at < 0)
        return;
    n = (int)strlen(ev->text);
    sx_span_at[sx_span_n] = ev->at;
    sx_span_len[sx_span_n] = n;
    sx_span_n++;
}

static void sx_ev_settext(struct sx_ev *ev, const char *s, int n)
{
    if (s == NULL || n <= 0 || n >= NAMESIZE) {
        ev->kind = SX_EV_POISON;
        ev->text[0] = 0;
        return;
    }
    memcpy(ev->text, s, (size_t)n);
    ev->text[n] = 0;
}

static void sx_ev_push(int kind, int op, int64_t val, const char *text, int ntext, int at)
{
    struct sx_ev *ev;

    if (c_fold_hold || sx_depth <= 0)
        return;
    if (sx_ovf)
        return;
    if (unary_nest > SX_MAX)
        kind = SX_EV_POISON;
    if (sx_ev_n >= SX_EV_MAX) {
        sx_ovf = 1;
        return;
    }
    ev = &sx_evs[sx_ev_n++];
    ev->kind = (unsigned char)kind;
    ev->op = (unsigned char)op;
    ev->at = at;
    ev->val = val;
    ev->text[0] = 0;
    if (kind == SX_EV_IDENT || kind == SX_EV_CONST
        || kind == SX_EV_DOT || kind == SX_EV_ARROW)
        sx_ev_settext(ev, text, ntext);
}

int sx_rec_enter(void)
{
    int base;

    if (c_fold_hold)
        return sx_ev_n;
    if (sx_depth == 0) {
        sx_ev_n = 0;
        sx_ovf = 0;
    }
    base = sx_ev_n;
    sx_depth++;
    return base;
}

void sx_rec_leave(void)
{
    if (c_fold_hold)
        return;
    if (sx_depth > 0)
        sx_depth--;
}

int sx_ev_mark(void)
{
    return sx_ev_n;
}

void sx_ev_ident(const char *name)
{
    int n = 0;

    if (name != NULL)
        n = (int)strlen(name);
    sx_ev_push(SX_EV_IDENT, 0, 0, name, n, -1);
}

void sx_ev_const(int64_t val, const char *spell, int nspell, int at)
{
    sx_ev_push(SX_EV_CONST, 0, val, spell, nspell, at);
}

void sx_ev_unary(int op)
{
    sx_ev_push(SX_EV_UNARY, op, 0, NULL, 0, -1);
}

void sx_ev_bin(int op)
{
    sx_ev_push(SX_EV_BIN, op, 0, NULL, 0, -1);
}

void sx_ev_index(void)
{
    sx_ev_push(SX_EV_INDEX, 0, 0, NULL, 0, -1);
}

void sx_ev_member(int arrow, const char *name)
{
    int n = 0;

    if (name != NULL)
        n = (int)strlen(name);
    sx_ev_push(arrow ? SX_EV_ARROW : SX_EV_DOT, 0, 0, name, n, -1);
}

void sx_ev_poison(void)
{
    sx_ev_push(SX_EV_POISON, 0, 0, NULL, 0, -1);
}

static int sx_ev_eq(const struct sx_ev *a, const struct sx_ev *b)
{
    if (a->kind != b->kind || a->op != b->op)
        return 0;
    if (a->kind == SX_EV_IDENT || a->kind == SX_EV_CONST
        || a->kind == SX_EV_DOT || a->kind == SX_EV_ARROW)
        return strcmp(a->text, b->text) == 0;
    return 1;
}

/* Shift count and mask, the old sx_exact: the constant, then one
   optional unary +. A minus stays wide, including - -7, whose value
   is 7. Events are innermost first. Grouping has no event. */
static int sx_pull_exact(const struct sx_ev *ev, int n, int *ip, int64_t *val)
{
    int i = *ip;

    if (i >= n || ev[i].kind != SX_EV_CONST)
        return 0;
    *val = ev[i].val;
    i++;
    if (i < n && ev[i].kind == SX_EV_UNARY) {
        if (ev[i].op != '+')
            return 0;
        i++;
        if (i < n && ev[i].kind == SX_EV_UNARY)
            return 0;
    }
    *ip = i;
    return 1;
}

/* Multiplier, the old sx_const plus sx_lit. One optional + directly
   on the constant, then any number of unary -. + -27 and + +27 stay
   wide: the extra sign is not the literal's own plus. - negates in
   unsigned so the signed minimum is defined. */
static int sx_pull_mulconst(const struct sx_ev *ev, int n, int *ip, int64_t *val)
{
    int i = *ip;
    int64_t v;

    if (i >= n || ev[i].kind != SX_EV_CONST)
        return 0;
    v = ev[i].val;
    i++;
    if (i < n && ev[i].kind == SX_EV_UNARY && ev[i].op == '+')
        i++;
    while (i < n && ev[i].kind == SX_EV_UNARY && ev[i].op == '-') {
        v = (int64_t)(0 - (uint64_t)v);
        i++;
    }
    if (i < n && ev[i].kind == SX_EV_UNARY)
        return 0;
    *ip = i;
    *val = v;
    return 1;
}

/* Left events, then >> 7, an optional & 1, and an optional * C.
   C defaults to 1. bare is an unsigned or bool left, whose >> 7 is
   already 0 or 1. Anything left over is not this pattern. */
static int sx_match_rhs(const struct sx_ev *left, int nL,
                        const struct sx_ev *rhs, int nR, int bare, int64_t *c)
{
    int i;
    int try;
    int64_t v = 0;

    sx_span_n = 0;
    if (nL <= 0 || nL > nR)
        return 0;
    for (i = 0; i < nR; i++) {
        if (rhs[i].kind == SX_EV_POISON)
            return 0;
    }
    for (i = 0; i < nL; i++) {
        if (left[i].kind == SX_EV_POISON)
            return 0;
        if (!sx_ev_eq(&left[i], &rhs[i]))
            return 0;
    }
    try = i;
    if (!sx_pull_exact(rhs, nR, &i, &v) || v != 7)
        return 0;
    sx_span_add(&rhs[try]);
    if (i >= nR || rhs[i].kind != SX_EV_BIN || rhs[i].op != SXOP_SHR)
        return 0;
    i++;
    try = i;
    if (sx_pull_exact(rhs, nR, &try, &v) && v == 1
        && try < nR && rhs[try].kind == SX_EV_BIN && rhs[try].op == SXOP_AND) {
        sx_span_add(&rhs[i]);
        i = try + 1;
    } else if (!bare)
        return 0;
    try = i;
    if (sx_pull_mulconst(rhs, nR, &try, &v)
        && try < nR && rhs[try].kind == SX_EV_BIN && rhs[try].op == SXOP_MUL) {
        sx_span_add(&rhs[i]);
        i = try + 1;
        *c = v;
    } else
        *c = 1;
    return i == nR;
}

static void sx_snap_save(struct sx_snap *s)
{
    s->lptr = lptr;
    s->lineno = lineno;
    s->zsp = Zsp;
    s->paren = paren_nest;
    s->call = call_nest;
    s->errcnt = errcnt;
    s->nxtlab = nxtlab;
    s->litptr = litptr;
    s->gltptr = gltptr;
    s->litlab = litlab;
    s->vol = c_vol_loads;
    s->eof = eof;
    s->unary = unary_nest;
    s->tr = c_trunc_uchar;
    s->tr_p = c_trunc_uchar_paren;
    s->tr_c = c_trunc_uchar_call;
    s->cast = c_uchar_cast;
    s->cast_p = c_uchar_cast_paren;
    s->cast_c = c_uchar_cast_call;
    s->hold = c_shiftxor_hold;
    s->skip = c_skip_uchar_extend;
    s->skipped = c_skipped_uchar_extend;
    s->fold = c_fold_hold;
    s->addroff = c_addroff_term;
    s->squiet = spec_quiet;
    s->serrs = spec_errs;
    s->fps = buffer_fps_num;
    s->floatpack = need_floatpack;
    s->locptr = locptr;
    s->glbcnt = glbcnt;
    bigconst_mark_save(&s->bq);
}

static void sx_snap_restore_hit(struct sx_snap *s)
{
    bigconst_mark_restore(&s->bq);
    nxtlab = s->nxtlab;
    litptr = s->litptr;
    gltptr = s->gltptr;
    litlab = s->litlab;
    c_vol_loads = s->vol;
    c_shiftxor_hold = s->hold;
    c_skip_uchar_extend = s->skip;
    c_skipped_uchar_extend = s->skipped;
    c_fold_hold = s->fold;
    c_addroff_term = s->addroff;
    spec_quiet = s->squiet;
    need_floatpack = s->floatpack;
}

/* The hold could not store a line. Put every row back so the ordinary
   parse starts where this one did. A miss does not use this. */
static void sx_snap_rewind(struct sx_snap *s, char *stage_at)
{
    bigconst_mark_restore(&s->bq);
    lptr = s->lptr;
    lineno = s->lineno;
    Zsp = s->zsp;
    paren_nest = s->paren;
    call_nest = s->call;
    errcnt = s->errcnt;
    nxtlab = s->nxtlab;
    litptr = s->litptr;
    gltptr = s->gltptr;
    litlab = s->litlab;
    c_vol_loads = s->vol;
    eof = s->eof;
    unary_nest = s->unary;
    c_trunc_uchar = s->tr;
    c_trunc_uchar_paren = s->tr_p;
    c_trunc_uchar_call = s->tr_c;
    c_uchar_cast = s->cast;
    c_uchar_cast_paren = s->cast_p;
    c_uchar_cast_call = s->cast_c;
    c_shiftxor_hold = s->hold;
    c_skip_uchar_extend = s->skip;
    c_skipped_uchar_extend = s->skipped;
    c_fold_hold = s->fold;
    c_addroff_term = s->addroff;
    spec_quiet = s->squiet;
    spec_errs = s->serrs;
    buffer_fps_num = s->fps;
    need_floatpack = s->floatpack;
    locptr = s->locptr;
    glbcnt = s->glbcnt;
    if (stage_at) {
        stagenext = stage_at;
        *stagenext = 0;
    }
}

static int sx_snap_declines(const struct sx_snap *s)
{
    if (lineno != s->lineno || eof != s->eof)
        return 1;
    if (paren_nest != s->paren || call_nest != s->call || unary_nest != s->unary)
        return 1;
    if (c_vol_loads != s->vol)
        return 1;
    if (spec_errs != s->serrs || buffer_fps_num != s->fps)
        return 1;
    if (locptr != s->locptr || glbcnt != s->glbcnt)
        return 1;
    if (c_trunc_uchar != s->tr || c_trunc_uchar_paren != s->tr_p
        || c_trunc_uchar_call != s->tr_c)
        return 1;
    if (c_uchar_cast != s->cast || c_uchar_cast_paren != s->cast_p
        || c_uchar_cast_call != s->cast_c)
        return 1;
    return 0;
}

/* 1: stage rewound and the short form emitted. 0: the parse stands.
   Either way the big-constant mark is released here. */
static int sx_commit(const struct sx_cand *cand, struct sx_snap *snap,
                     int base, const LVALUE *keep, LVALUE *lval,
                     int *span_n, int *span_at, int *span_len)
{
    int end;
    int i;
    int64_t c = 1;

    end = sx_ev_n;
    if (sx_ovf || sx_snap_declines(snap)
        || base < 0 || end < base || end > SX_EV_MAX
        || lptr < snap->lptr || !sx_pure(snap->lptr, lptr)
        || sx_volatile_span(snap->lptr, lptr)
        || !(sx_cast_closes(lptr) || sx_trunc_closes(lptr))
        || !sx_match_rhs(cand->ev, cand->ev_n, sx_evs + base, end - base, cand->bare, &c)) {
        bigconst_mark_keep(&snap->bq);
        return 0;
    }
    /* Copy before rvalue. A nested take overwrites sx_span_*. */
    *span_n = sx_span_n;
    for (i = 0; i < sx_span_n && i < 3; i++) {
        span_at[i] = sx_span_at[i];
        span_len[i] = sx_span_len[i];
    }
    sx_snap_restore_hit(snap);
    stagenext = cand->load;
    *stagenext = 0;
    Zsp = cand->zload;
    {
        /* The old take loads this value while lptr is still on the
           right-hand side. The parse has already moved lptr to the
           end. Put it back for the load's diagnostics, then restore
           the end so the caller continues after the expression. */
        LVALUE loaded = cand->src;
        int at = lptr;

        lptr = snap->lptr;
        rvalue(&loaded);
        lptr = at;
    }
    sx_emit(c);
    *lval = *keep;
    lval->symbol = NULL;
    lval->ltype = type_int;
    lval->indirect_kind = KIND_NONE;
    lval->ptr_type = KIND_NONE;
    lval->is_const = 0;
    lval->const_val = 0;
    lval->int_const_valid = 0;
    lval->hex_valid = 0;
    lval->binop = zxor;
    lval->val_type = KIND_INT;
    lval->flags = FLAGS_NONE;
    lval->cast_type = NULL;
    lval->offset = 0;
    lval->base_offset = 0;
    lval->vol_read = 0;
    return 1;
}

void clear_uchar_shift1(void)
{
    sx_note.on = 0;
}

void note_uchar_shift1(const LVALUE *src, char *stage_load, int zsp_load,
                       char *stage_after, int zsp_after, int op_lo, int op_hi,
                       int ev_base, int ev_end)
{
    int i;
    int n;

    sx_note.on = 0;
    /* A call argument is copied, then parsed again. Either pass would
       rewind lptr across text the copy still has to echo. */
    if (c_shiftxor_hold)
        return;
    if (!src || stage_load == NULL || stage_after == NULL || stage_after < stage_load)
        return;
    if (!sx_byte_lvalue(src, op_lo, op_hi))
        return;
    i = sx_sp(lptr);
    while (line[i] == ')') {
        i++;
        i = sx_sp(i);
    }
    if (line[i] != '^' || line[i + 1] == '=' || line[i + 1] == '^')
        return;
    /* The xor plunge clears this buffer. The copy is the left operand. */
    if (sx_ovf || ev_base < 0 || ev_end < ev_base || ev_end > sx_ev_n)
        return;
    n = ev_end - ev_base;
    if (n <= 0 || n > SX_EV_MAX)
        return;
    for (i = 0; i < n; i++) {
        if (sx_evs[ev_base + i].kind == SX_EV_POISON)
            return;
        sx_note.ev[i] = sx_evs[ev_base + i];
    }
    sx_note.ev_n = n;
    sx_note.bare = src->ltype->isunsigned || src->ltype->isbool;
    sx_note.src = *src;
    sx_note.load = stage_load;
    sx_note.after = stage_after;
    sx_note.zload = zsp_load;
    sx_note.zafter = zsp_after;
    sx_note.line = lineno;
    sx_note.on = 1;
}

/* Rewind the wide shift and emit n byte adds. The count was already
   parsed, so lptr stays. A GF note still owns a following xor. */
int take_uchar_shift_plain(const LVALUE *src, char *stage_load, int zsp_load,
                           int n, int op_lo, int op_hi, LVALUE *lval)
{
    LVALUE loaded;

    if (sx_note.on || c_shiftxor_hold)
        return 0;
    if (!src || !lval || stage_load == NULL || n < 1 || n > 7)
        return 0;
    if (!sx_byte_lvalue(src, op_lo, op_hi))
        return 0;
    if (!(sx_cast_closes(lptr) || sx_trunc_closes(lptr)))
        return 0;
    stagenext = stage_load;
    *stagenext = 0;
    Zsp = zsp_load;
    loaded = *src;
    rvalue(&loaded);
    sx_emit_adds(n);
    lval->symbol = NULL;
    lval->ltype = type_int;
    lval->indirect_kind = KIND_NONE;
    lval->ptr_type = KIND_NONE;
    lval->is_const = 0;
    lval->const_val = 0;
    lval->int_const_valid = 0;
    lval->hex_valid = 0;
    lval->binop = NULL;
    lval->val_type = KIND_INT;
    lval->flags = FLAGS_NONE;
    lval->cast_type = NULL;
    lval->offset = 0;
    lval->base_offset = 0;
    lval->vol_read = 0;
    return 1;
}

static void sx_diag_emit(int i)
{
    fputs(sx_diag[i].text, stderr);
    if (!sx_diag[i].err)
        return;
    ++errcnt;
    if (errcnt < MAXERRORS)
        return;
    fprintf(stderr, "\nMaximum (%d) number of errors reached, aborting!\n", MAXERRORS);
    ccabort();
}

/* The length is known before any byte is copied. A line that does not
   fit, or a full table, declines the match. The same start line is
   still in the buffer, so the ordinary parse prints the lines. A
   moved line cannot be read again: the held lines print now, in
   order, and the rest print as they are raised. */
int sx_diag_overflow(void)
{
    if (sx_spec_arm <= 0)
        return 0;
    /* Every depth. An inner parse must not swallow a line the outer
       parse has already decided to print. */
    if (sx_diag_live)
        return 0;
    if (sx_replay_sp > 0 && lineno == sx_diag_line0 && eof == sx_diag_eof0) {
        sx_replay_now = 1;
        return 1;
    }
    sx_diag_flush();
    sx_diag_live = 1;
    sx_diag_force = 1;
    return 0;
}

/* Called after the diagnostic va_list is ended. A pending same-line
   overflow replays that level and does not return. */
void sx_diag_check(void)
{
    struct sx_rep *fr;

    if (!sx_replay_now || sx_replay_sp <= 0)
        return;
    sx_replay_now = 0;
    fr = &sx_replay_stk[sx_replay_sp - 1];
    longjmp(fr->jmp, 1);
}

int sx_diag_hold(const char *text, int col, int is_err)
{
    size_t n;

    if (sx_spec_arm <= 0 || text == NULL)
        return 0;
    if (sx_diag_live)
        return 0;
    n = strlen(text);
    if (n == 0 || n >= SX_DIAG_TEXT || sx_diag_n >= SX_DIAG_MAX)
        return sx_diag_overflow();
    memcpy(sx_diag[sx_diag_n].text, text, n + 1);
    sx_diag[sx_diag_n].col = col;
    sx_diag[sx_diag_n].err = is_err;
    sx_diag_n++;
    return 1;
}

void sx_diag_flush(void)
{
    int i;

    for (i = 0; i < sx_diag_n; i++)
        sx_diag_emit(i);
    sx_diag_n = 0;
}

static int sx_col_in_spans(int col, int span_n, const int *span_at, const int *span_len)
{
    int i;

    for (i = 0; i < span_n && i < 3; i++) {
        if (span_at[i] < 0 || span_len[i] < 0)
            continue;
        if (col >= span_at[i] && col <= span_at[i] + span_len[i])
            return 1;
    }
    return 0;
}

/* hit: keep skeleton-literal lines and drop the repeated operand.
   arm still set: an outer speculative parse owns the lines.
   arm clear: print this parse's lines and remove them. */
static void sx_diag_finish(int hit, int mark, int end_parse,
                           int span_n, const int *span_at, const int *span_len)
{
    int i;
    int w;
    int tail;

    if (mark < 0)
        mark = 0;
    if (mark > sx_diag_n)
        mark = sx_diag_n;
    if (end_parse < mark)
        end_parse = mark;
    if (end_parse > sx_diag_n)
        end_parse = sx_diag_n;
    w = end_parse;
    if (hit) {
        w = mark;
        for (i = mark; i < end_parse; i++) {
            if (!sx_col_in_spans(sx_diag[i].col, span_n, span_at, span_len))
                continue;
            if (w != i)
                sx_diag[w] = sx_diag[i];
            w++;
        }
        tail = sx_diag_n - end_parse;
        if (tail > 0 && w != end_parse)
            memmove(&sx_diag[w], &sx_diag[end_parse], (size_t)tail * sizeof sx_diag[0]);
        sx_diag_n = w + tail;
    }
    if (sx_spec_arm > 0)
        return;
    for (i = mark; i < w; i++)
        sx_diag_emit(i);
    tail = sx_diag_n - w;
    if (tail > 0)
        memmove(&sx_diag[mark], &sx_diag[w], (size_t)tail * sizeof sx_diag[0]);
    sx_diag_n = mark + tail;
}

/* Abandon this level's speculative parse and run it as an ordinary
   parse. Parent capture is restored first, so a nested replay is
   held by the outer level and an outermost replay prints. */
static void sx_replay_run(struct sx_rep *fr)
{
    sx_replay_sp = (int)(fr - sx_replay_stk);
    sx_replay_now = 0;
    sx_spec_arm = fr->spec_arm0;
    sx_depth = fr->depth0;
    sx_diag_n = fr->diag_mark;
    sx_diag_ovf = fr->ovf0;
    sx_diag_line0 = fr->line0;
    sx_diag_eof0 = fr->eof0;
    sx_diag_live = fr->live;
    sx_diag_force = fr->force;
    sx_ev_n = fr->ev_base;
    sx_ovf = fr->ev_ovf;
    sx_note.on = 0;
    sx_snap_rewind(&fr->snap, fr->stage_at);
    stkcount = fr->stk_at;
    *fr->lval = fr->keep;
    plnge2a(fr->heir, fr->lval, fr->lval2, fr->oper, fr->doper,
            fr->constoper, fr->dconstoper);
}

/*
 * binary plunge to lower level (not for +/-)
 */
void plnge2a(int (*heir)(LVALUE* lval), LVALUE* lval, LVALUE* lval2, void (*oper)(LVALUE *lval),
             void (*doper)(LVALUE *lval), void (*constoper)(LVALUE *lval, int64_t constval),
             int (*dconstoper)(LVALUE *lval, double constval, int isrhs))
{
    char *before, *start;
    char *before_constlval, *start_constlval;
    int   savesp;
    Kind   lhs_val_type = lval->val_type;
    Kind   rhs_val_type;
    int   lval1_wasconst = 0;
    int   left_uns = 0;
    int   right_uns = 0;
    int   shift_narrow = 0;
    Type  *cmp_left = NULL;
    Type  *cmp_right = NULL;
    struct fold_types fold_types = {0};

    /* Comparisons, shifts and bitwise results are not the wide string. */
    lval->wide_lit = 0;
    lval->wide_conv = 0;
    lval->wide_elem = 0;
    /* The recorded x<<1 belongs to this xor only while the stage still
       ends on that shift. The right-hand side is parsed for real. A hit
       rewinds to the byte load. A miss keeps the code just parsed.
       Clearing the note first lets an inner xor arm its own candidate.
       Diagnostics from this parse are held until the hit is known.
       A line that does not fit the hold declines. While the start
       line is still buffered, the ordinary parse prints each
       diagnostic once. A moved line prints them as they are raised. */
    if (oper == zxor && sx_note.on) {
        if (stagenext != sx_note.after || Zsp != sx_note.zafter || lineno != sx_note.line)
            sx_note.on = 0;
        else {
            struct sx_cand cand = sx_note;
            struct sx_snap snap;
            LVALUE keep = *lval;
            char *stage_at;
            int stk_at;
            int ovf_at;
            int ev_ovf;
            int base;
            int diag_mark;
            int diag_end;
            int hit;
            int span_n = 0;
            int span_at[3];
            int span_len[3];
            int save_line0;
            int save_eof0;
            int save_live;
            int save_force;
            int armed = 0;
            struct sx_rep *volatile fr = NULL;

            sx_note.on = 0;
            sx_snap_save(&snap);
            stage_at = stagenext;
            stk_at = stkcount;
            ev_ovf = sx_ovf;
            diag_mark = sx_diag_n;
            ovf_at = sx_diag_ovf;
            /* A new outermost capture starts quiet. A nested level
               keeps the outer live/force flags: the outer owns them. */
            if (sx_spec_arm == 0) {
                sx_diag_live = 0;
                sx_diag_force = 0;
            }
            save_line0 = sx_diag_line0;
            save_eof0 = sx_diag_eof0;
            save_live = sx_diag_live;
            save_force = sx_diag_force;
            sx_diag_line0 = lineno;
            sx_diag_eof0 = eof;
            if (sx_replay_sp < SX_REPLAY_MAX) {
                fr = &sx_replay_stk[sx_replay_sp];
                fr->spec_arm0 = sx_spec_arm;
                fr->depth0 = sx_depth;
                fr->diag_mark = diag_mark;
                fr->ovf0 = ovf_at;
                fr->line0 = save_line0;
                fr->eof0 = save_eof0;
                fr->live = save_live;
                fr->force = save_force;
                fr->snap = snap;
                fr->stage_at = stage_at;
                fr->stk_at = stk_at;
                fr->ev_ovf = ev_ovf;
                fr->ev_base = sx_ev_n;
                fr->lval = lval;
                fr->lval2 = lval2;
                fr->keep = keep;
                fr->heir = heir;
                fr->oper = oper;
                fr->doper = doper;
                fr->constoper = constoper;
                fr->dconstoper = dconstoper;
                if (setjmp(fr->jmp) != 0) {
                    sx_replay_run(fr);
                    return;
                }
                sx_replay_sp++;
                armed = 1;
            }
            sx_spec_arm++;
            base = sx_rec_enter();
            if (fr)
                fr->ev_base = base;
            plnge2a(heir, lval, lval2, oper, doper, constoper, dconstoper);
            sx_rec_leave();
            sx_spec_arm--;
            if (armed)
                sx_replay_sp--;
            diag_end = sx_diag_n;
            /* This level's force joins the outer level. Only the
               outermost clears it, after every held line is out. */
            if (sx_diag_force)
                save_force = 1;
            if (sx_diag_live)
                save_live = 1;
            sx_diag_line0 = save_line0;
            sx_diag_eof0 = save_eof0;
            sx_diag_live = save_live;
            sx_diag_force = save_force;
            if (sx_diag_force) {
                bigconst_mark_keep(&snap.bq);
                if (sx_spec_arm == 0) {
                    sx_diag_flush();
                    sx_diag_force = 0;
                    sx_diag_live = 0;
                }
                return;
            }
            /* Same line: the buffer still holds the source, so the
               ordinary parse can print what the hold could not store. */
            if (sx_diag_ovf != ovf_at
                && lineno == snap.lineno && eof == snap.eof) {
                sx_diag_n = diag_mark;
                sx_diag_ovf = ovf_at;
                sx_ev_n = base;
                sx_ovf = ev_ovf;
                sx_snap_rewind(&snap, stage_at);
                stkcount = stk_at;
                *lval = keep;
                plnge2a(heir, lval, lval2, oper, doper, constoper, dconstoper);
                return;
            }
            if (sx_diag_ovf != ovf_at) {
                bigconst_mark_keep(&snap.bq);
                if (sx_spec_arm == 0)
                    sx_diag_finish(0, diag_mark, diag_end, 0, NULL, NULL);
                return;
            }
            hit = sx_commit(&cand, &snap, base, &keep, lval, &span_n, span_at, span_len);
            sx_diag_finish(hit, diag_mark, diag_end, span_n, span_at, span_len);
            return;
        }
    }
    if (oper != zxor)
        clear_uchar_shift1();

    savesp = Zsp;
    setstage(&before, &start);
    if (lval->is_const) {
        /* constant on left not loaded yet */
        lval1_wasconst = 1;

        /* Get RHS */
        if (plnge1(heir, lval2))
            rvalue(lval2);
        rhs_val_type = lval2->val_type;
        right_uns = lval2->ltype && lval2->ltype->isunsigned;
        save_integer_fold_types(lval, lval2, &fold_types);
        setstage(&before_constlval, &start_constlval);

        if ( kind_is_decimal(lval->val_type) && lval2->is_const == 0 ) { // FLOATCONST + lvalue
            if ( kind_is_decimal(lval2->val_type)) {
                // If the RHS (non constant) is a float, then use its type 
                lval->val_type = lval2->val_type;
                lval->ltype = lval2->ltype;
             }

            if ( lval2->val_type != lval->val_type ) {  // TODO, always?
                zconvert_to_decimal(lval2->val_type, lval->val_type, lval2->ltype->isunsigned);
                lval2->val_type = lval->val_type;
                lval2->ltype = lval->ltype;
            }

            // Try the const operator
            if ( dconstoper != NULL ) {
                if ( dconstoper(lval, lval->const_val, 0)) {
                    lval->is_const = 0;
                    return;
                }
            }

            // This push/load/swap combo is picked up by an optimisation rule as necessary
            gen_push_float(lval2->val_type);
            load_constant(lval); // This is a float
            if ( !operator_is_commutative(oper) ) {
                gen_swap_float(lval->val_type);
            }
        } else if ( kind_is_decimal(lval2->val_type) && lval2->is_const == 0 ) {  // INTCONST + floatlvalue
            /* On stack we've got the double, load the constant (which is an integral type) as a double */
            if ( dconstoper != NULL ) {
                if ( dconstoper(lval2, lval->const_val, 0)) {
                    lval->is_const = 0;
                    lval->val_type = lval2->val_type;
                    lval->ltype = lval2->ltype;
                    return;
                }
            }
            gen_push_float(lval2->val_type);

            lval->val_type = lval2->val_type;
            lval->ltype = lval2->ltype;

            load_constant(lval);  
            /* division isn't commutative so we need to swap over' */
            if ( !operator_is_commutative(oper) ) {
                gen_swap_float(lval->val_type);
            }
        } else if (lval->val_type == KIND_LONGLONG) {
            int plain = integer_operand(lval) && integer_operand(lval2);

            widenintegers(lval, lval2);
            /* The value is already the common width. Keeping the original
               unsigned flag makes `(-1LL) / u` an unsigned division. */
            if (plain) {
                lval2->val_type = lval->val_type;
                lval2->ltype = lval->ltype;
            } else {
                lval2->val_type = KIND_LONGLONG;
                lval2->ltype = lval2->ltype->isunsigned ? type_ulonglong : type_longlong;
            }
            if (lval->int_const_valid)
                vllongconst_tostack_exact(lval->int_const_val);
            else
                vllongconst_tostack(lval->const_val);
        } else if (lval->val_type == KIND_LONG) {
            int plain = integer_operand(lval) && integer_operand(lval2);

            widenintegers(lval, lval2);
            if (plain) {
                lval2->val_type = lval->val_type;
                lval2->ltype = lval->ltype;
            } else {
                lval2->val_type = KIND_LONG;
                lval2->ltype = lval2->ltype->isunsigned ? type_ulong : type_long;
            }
            if (lval->int_const_valid)
                vlongconst_tostack_exact((uint32_t)lval->int_const_val);
            else
                vlongconst_tostack(lval->const_val);
        } else {
            if ( lval2->val_type == KIND_LONGLONG ) {
                if (integer_operand(lval) && integer_operand(lval2)) {
                    int width, uns;
                    int64_t sv = lval->int_const_valid ? integer_signed_value(lval)
                               : (lval->ltype->isunsigned ? (int64_t)(uint64_t)lval->const_val
                                                          : (int64_t)lval->const_val);
                    uint64_t bits;

                    /* The primary already holds the right-hand value. Push
                       this constant at the common width. `3 / s` is 3. */
                    common_integer(lval->ltype, lval2->ltype, &width, &uns);
                    bits = uns ? unsigned_low(sv, width) : (uint64_t)signed_low(sv, width);
                    set_common_integer(lval, lval->ltype, lval2->ltype);
                    vllongconst_tostack_exact(bits);
                } else {
                    if (lval2->int_const_valid)
                        vllongconst_tostack_exact(lval2->int_const_val);
                    else
                        vllongconst_tostack(lval2->const_val);
                    lval->val_type = KIND_LONGLONG;
                    lval->ltype = lval->ltype->isunsigned ? type_ulonglong : type_longlong;
                }
            } else if ( lval2->val_type == KIND_LONG ) {
                if (lval2->int_const_valid)
                    vlongconst_tostack_exact((uint32_t)lval2->int_const_val);
                else
                    vlongconst_tostack(lval->const_val);
                /* `0x8000u / s` is signed when s is a signed long. */
                if (integer_operand(lval) && integer_operand(lval2))
                    set_common_integer(lval, lval->ltype, lval2->ltype);
                else {
                    lval->val_type = KIND_LONG;
                    lval->ltype = lval->ltype->isunsigned ? type_ulong : type_long;
                }
            } else if ( lval2->val_type == KIND_CPTR ) {
                /* A far pointer is 24 bits. A load clears D. Mask the
                   constant to that width, or `0x01020304 == 0x01020304`
                   compares a 32-bit value with a 24-bit value and folds
                   to 0. Both-constant folding keeps the CPTR type so
                   integer_bits masks both sides. */
                uint32_t bits = lval->int_const_valid
                    ? (uint32_t)lval->int_const_val & 0xffffffu
                    : (uint32_t)lval->const_val & 0xffffffu;
                vlongconst_tostack(bits);
                if (!lval2->is_const) {
                    lval->val_type = KIND_LONG;
                    lval->ltype = lval->ltype->isunsigned ? type_ulong : type_long;
                }
            } else {
                const2(lval->const_val);
            }
        }
    } else {
        /* non-constant on left */
        int  beforesp = Zsp;
        int savestkcount = stkcount;
        setstage(&before_constlval, &start_constlval);

        if ( lval->val_type == KIND_CARRY) {
            force(KIND_INT, KIND_CARRY, 0, 0, 0, 0);
            setstage(&before, &start);
            lval->val_type = lhs_val_type = KIND_INT;
            lval->ltype = type_int;
        }
        gen_push_primary(lval);

        if (plnge1(heir, lval2))
            rvalue(lval2);
        rhs_val_type = lval2->val_type;

        if (lval2->is_const) {

            /* constant on right, primary loaded */
            lval->const_val = lval2->const_val; 
            lval->int_const_val = lval2->int_const_val;
            lval->int_const_valid = lval2->int_const_valid;
            lval->hex_valid = lval2->hex_valid;
            lval->hex_sign = lval2->hex_sign;
            lval->hex_exp = lval2->hex_exp;
            lval->hex_sig = lval2->hex_sig;

            /* djm, load double reg for long operators */
            if (  kind_is_decimal(lval2->val_type) || kind_is_decimal(lval->val_type) ) {
                 clearstage(before_constlval, NULL);
                 Zsp = beforesp;
                 stkcount = savestkcount;


                 // Convert to a float (if operator is valid for floats). fixed point allow more operators
                 if ( !kind_is_decimal(lval->val_type)) {
                     zconvert_to_decimal(lval->val_type, lval2->val_type, lval->ltype->isunsigned);
                     lval->val_type = lval2->val_type;
                     lval->ltype = lval2->ltype;
                 }

                 if ( doper == zdiv && kind_is_floating(lval->val_type)) {
                     doper = mult;
                     dconstoper = mult_dconst;
                     lval2->const_val = 1. / lval2->const_val;
                     lval2->hex_valid = 0;
                 }
                 if ( dconstoper != NULL ) {
                     if ( dconstoper(lval, lval2->const_val, 1)) {
                         return;
                     }
                 }
                 gen_push_float(lval->val_type);
                 if ( kind_is_decimal(lval->val_type) ) {
                     lval2->val_type = lval->val_type;
                     lval2->ltype = lval->ltype;
                 } 
                 load_constant(lval2);
            } else if (lval->val_type == KIND_LONGLONG  || lval2->val_type == KIND_LONGLONG ) {
                /* Load at the wider width. Keep the constant's own type for
                   the usual arithmetic conversions: an unsigned int must not
                   become an unsigned long long just to be loaded. */
                Type *saved = lval2->ltype;
                lval2->val_type = KIND_LONGLONG;
                lval2->ltype = saved && saved->isunsigned ? type_ulonglong : type_longlong;
                load_constant(lval2);
                if (saved)
                    lval2->ltype = saved;
            } else if (lval->val_type == KIND_LONG  || lval2->val_type == KIND_LONG ) {
                /* Same for long. `(-1L) / 0x8000u` is a signed long division. */
                Type *saved = lval2->ltype;
                lval2->val_type = KIND_LONG;
                lval2->ltype = saved && saved->isunsigned ? type_ulong : type_long;
                load_constant(lval2);
                if (saved)
                    lval2->ltype = saved;
            } else if (lval->val_type == KIND_CPTR  || lval2->val_type == KIND_CPTR ) {
                if (lval2->val_type == KIND_CPTR) {
                    if (lval2->int_const_valid)
                        lval2->int_const_val &= 0xffffffULL;
                    else
                        lval2->const_val = (uint32_t)lval2->const_val & 0xffffffu;
                }
                lval2->val_type = KIND_LONG;
                lval2->ltype = lval2->ltype->isunsigned ? type_ulong : type_long;
                load_constant(lval2);
            } else if ( kind_is_fixed(lval->val_type)) {
                lval2->val_type = lval->val_type;
                lval2->ltype = lval->ltype;
                load_constant(lval2);         
            } else {
                vconst(lval2->const_val);
            }

            if (lval2->const_val == 0 && (oper == zdiv || oper == zmod)) {
                /* Note, a redundant load of lval has been done, this can be taken out by the optimiser */
                clearstage(before, 0);
                Zsp = savesp;
                lval->const_val = 0;
                lval->hex_valid = 0;
                load_constant(lval);
                warningfmt("division-by-zero","Division by zero, result set to be zero");
                return;
            }
        }
        if ((oper == asr || oper == asl) && !lval->ptr_type && !lval2->ptr_type
            && !kind_is_decimal(lval->val_type) && !kind_is_decimal(lval2->val_type)) {
            int lw = lval->val_type == KIND_LONGLONG ? 64
                   : (lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR) ? 32 : 16;
            int rw = lval2->val_type == KIND_LONGLONG ? 64
                   : (lval2->val_type == KIND_LONG || lval2->val_type == KIND_CPTR) ? 32 : 16;
            /* The count does not widen the shifted value. A wider count's
               low word is already in HL, or in __i64_acc. */
            if (lw < rw) {
                if (lval2->val_type == KIND_LONGLONG)
                    ol("ld\thl,(__i64_acc)");
                if (lw <= 16)
                    zpop();
                shift_narrow = 1;
            }
        }
        if (!shift_narrow && !kind_is_decimal(lval->val_type) && !kind_is_decimal(lval2->val_type) &&
            lval->val_type != KIND_LONG && lval2->val_type != KIND_LONG && lval->val_type != KIND_CPTR && lval2->val_type != KIND_CPTR &&
            lval->val_type != KIND_LONGLONG && lval2->val_type != KIND_LONGLONG ) {
            /* Gets the LHS back again for 16 bit operands */
            zpop();
        }
    }
    lval->is_const &= lval2->is_const;

    if ( doper != NULL || intcheck(lval,lval2) == 0 ) {
        // Fold constants if we can
        if ( lval->is_const && lval2->is_const ) {
            int is16bit;
            uint64_t exact_value;
            lval->hex_valid = 0;
            restore_integer_fold_types(lval, lval2, &fold_types);
            is16bit = lval->val_type == KIND_INT || lval->val_type == KIND_CHAR || lval2->val_type == KIND_INT || lval2->val_type == KIND_CHAR;
            if (lval->int_const_valid && lval2->int_const_valid
                && !kind_is_decimal(lhs_val_type)
                && !kind_is_decimal(rhs_val_type)
                && fold_integer_exact(lval, lval2, oper, &exact_value)) {
                set_exact_integer_result(lval, exact_value);
            } else if (fold_as_unsigned(lval->ltype) || fold_as_unsigned(lval2->ltype)) {
                /* The exact integer was the left operand, not this result. */
                lval->int_const_valid = 0;
                lval->const_val = calcun(lhs_val_type, lval->const_val, oper, rhs_val_type, lval2->const_val);
                // Promote char here
                if ( lval->val_type == KIND_CHAR && lval->const_val >= 256 ) {
                    lval->val_type = KIND_INT;
                    lval->ltype = type_uint;
                } 
            } else {
                lval->int_const_valid = 0;
                lval->const_val = calc(lhs_val_type, lval->const_val, oper, rhs_val_type, lval2->const_val, is16bit);
                if ( lval->val_type == KIND_CHAR && (lval->const_val < -127 || lval->const_val > 127) ) {
                    lval->val_type = KIND_INT;
                    lval->ltype = type_int;
                }
            }

            /* A folded comparison is int. Arithmetic keeps the floating type.
               The non-constant path below already stores an int result. */
            if ( kind_is_floating(lhs_val_type) || kind_is_floating(rhs_val_type) ) {
                if (operator_is_comparison(oper)) {
                    lval->val_type = KIND_INT;
                    lval->ltype = type_int;
                } else {
                    lval->val_type = KIND_DOUBLE;
                    lval->ltype = type_double;
                }
            }
            clearstage(before, 0);
            Zsp = savesp;
            return;
        }
        if (widen_if_float(lval, lval2, operator_is_commutative(oper))) {
            // We only end up in here if at least one of the operands is floating
            if ( doper == zmod ) {
                errorfmt("Cannot apply operator %% to floating point",1);
            }
            (*doper)(lval);
            /* result of comparison is int */
            if (doper != mult && doper != zdiv) {
                lval->val_type = KIND_INT;
                lval->ltype = type_int;
            }
            return;
        }
    }

    // If we've got here then, one or more of operands was non-constant

    // Widen the integer types. If we knew what the result type was going to be
    // we could choose not to do this. A shift then keeps the promoted left.
    // The usual-arithmetic type replaces ltype, so keep the left operand's
    // own signedness for the extension below. `take_u(x) == 32768L` zero-extends.
    {
        Type *shift_left = (oper == asr || oper == asl) ? lval->ltype : NULL;

        /* Snapshot the operand types before the common type replaces them.
           A later byte compare needs the char's own signedness. */
        cmp_left = lval->ltype;
        cmp_right = lval2->ltype;
        left_uns = lval->ltype && lval->ltype->isunsigned;
        if (!shift_narrow)
            widenintegers(lval, lval2);
        if (shift_left)
            restore_shift_result(lval, lval2, shift_left);
    }


    if ( lval->ptr_type || lval2->ptr_type ) {
        if ( !operator_is_comparison(oper)) {
            errorfmt("Invalid pointer arithmetic",1);
        } else {
            if ( (!lval->ptr_type && !lval1_wasconst) || (!lval2->ptr_type && !lval2->is_const) ) {
                warningfmt("incompatible-pointer-types", "Comparison of pointer with non-pointer value");
            }
            lval->binop = oper;
            (*oper)(lval);
        }
        return;
    }

    /* one or both operands not constant */
    if ( lval2->is_const == 0 && lval1_wasconst == 0 &&
        (lval->ltype->isunsigned != lval2->ltype->isunsigned) && (oper == zmod || oper == mult || oper == zdiv)) {
        warningfmt("signedness","Operation on different signedness!");
    }
    

    /* Special case handling for operation by constant */
    if ( constoper != NULL && (operator_is_commutative(oper) || lval2->is_const )
        && !(lval2->int_const_valid && lval2->val_type == KIND_LONGLONG
             && integer_constant_needs_exact(lval2))
        && !(lval1_wasconst && lval->int_const_valid
             && lval->val_type == KIND_LONGLONG
             && integer_constant_needs_exact(lval))) {
        int doconstoper = 0;
        int byte_cmp = 0;
        int byte_uns = 0;
        int byte_shift = 0;
        int64_t const_val;

        /* Check for comparisons being out of range, if so, return constant */
        if ( lval2->is_const && operator_is_comparison(oper)) {
            int     always = -1;

            lval2->binop = oper;
            if ( lhs_val_type == KIND_INT ) {
                always = check_range(lval2, -32768, 65535);
            } else if ( lhs_val_type == KIND_CHAR  ) {
                always = check_range(lval2, -128, 255);
            }
            lval2->binop = NULL;

            if ( always != -1 ) {
                warningfmt("limited-range", "Due to limited range of data type, expression is always %s", always ? "true" : "false");
                /* The result is the comparison: an int 0 or 1. The
                   operand constant is still in int_const_val, and a
                   cast would normalise that instead of this result. */
                lval->binop = NULL;
                lval->is_const = 1;
                lval->val_type = KIND_INT;
                lval->ltype = type_int;
                set_exact_integer_result(lval, (uint64_t)always);
                return;
            }
        }

        // Handle constant on RHS
        if ( lval2->is_const && kind_is_integer(lval->val_type) ) {
            doconstoper = 1;
            if ( lval2->ltype->isunsigned ) {
                if (lval2->ltype->kind == KIND_LONGLONG )
                    const_val = (uint64_t)lval2->const_val;
                else
                    const_val = (uint64_t)(int64_t)lval2->const_val;
            } else if (lval2->const_val > (long double)LLONG_MAX ) {
                    const_val = (int64_t)(uint64_t)lval2->const_val;
            } else {
                    const_val = (int64_t)lval2->const_val;
            }
            if (operator_is_comparison(oper) && cmp_left && cmp_left->kind == KIND_CHAR
                && promoted_char_holds(cmp_left->isunsigned, const_val)) {
                byte_cmp = 1;
                byte_uns = cmp_left->isunsigned;
            }
            /* An unsigned char promoted to int is zero-extended, and a
               right shift of a value in 0..255 always fits in a byte. Keep
               the narrow type so asr_const can rotate the low byte instead
               of calling the 16-bit shift loop. */
            if (oper == asr && cmp_left && cmp_left->kind == KIND_CHAR
                && cmp_left->isunsigned && const_val >= 0 && const_val < 8) {
                byte_shift = 1;
            }
            clearstage(before, 0);
            // Promote lhs if it's a smaller integer type than the constant.
            // force() is (dest, src, dest unsigned, src unsigned, const, dest bool). The
            // source signedness selects sign- or zero-extension.
            // A shift stays at the promoted left width. Widening it to a
            // long long count parks the value in __i64_acc, and asr_const
            // then shifts HL. `x >> 0ULL` must stay x.
            // A byte compare must not be widened first: the low byte is
            // already the promoted value.
            if (!byte_cmp && oper != asr && oper != asl && lhs_val_type < rhs_val_type) {
                force(rhs_val_type, lhs_val_type, lval2->ltype->isunsigned, left_uns,1, 0);
            }
        } else if ( lval1_wasconst && kind_is_integer(lval2->val_type) ) {
            /* Handle the case that the constant was on the left */
            doconstoper = 1;
            if ( lval->ltype->isunsigned ) {
                if (lval2->ltype->kind == KIND_LONGLONG )
                    const_val = (uint64_t)lval->const_val;
                else
                    const_val = (uint64_t)(int64_t)lval->const_val;
            } else if (lval->const_val > (long double)LLONG_MAX ) {
                    const_val = (int64_t)(uint64_t)lval->const_val;
            } else {
                const_val = (int64_t)lval->const_val;
            }
            if (operator_is_comparison(oper) && cmp_right && cmp_right->kind == KIND_CHAR
                && promoted_char_holds(cmp_right->isunsigned, const_val)) {
                byte_cmp = 1;
                byte_uns = cmp_right->isunsigned;
            }
            clearstage(before_constlval, 0);
            /* right_uns is the operand's own signedness. The common type
               may already have replaced lval2->ltype. A byte compare keeps
               the char load: widening it would only be discarded. */
            if (!byte_cmp)
                force(lhs_val_type, rhs_val_type, lval->ltype->isunsigned, right_uns,1, 0);
        }
        // If we should actually do the constant operation, do it
        if ( doconstoper ) {
            Zsp = savesp;
            if (byte_cmp)
                retag_char_compare(lval, byte_uns);
            if (byte_shift) {
                lval->val_type = KIND_CHAR;
                lval->ltype = type_uchar;
            }
            lval->binop = oper;
            constoper(lval, const_val);
            if (byte_shift) {
                lval->val_type = KIND_INT;
                lval->ltype = type_int;
            }
            return;
        }
    }

    /* Two chars of the same signedness. Promotion makes the operation an
       int, and the low bytes already are those promoted values. */
    if (operator_is_comparison(oper) && cmp_left && cmp_right
        && cmp_left->kind == KIND_CHAR && cmp_right->kind == KIND_CHAR
        && cmp_left->isunsigned == cmp_right->isunsigned)
        retag_char_compare(lval, cmp_left->isunsigned);

    /* The result type stays a signed int. The unsigned-char tag only
       selects the 8x8 multiply, which writes the full product into HL. */
    if (oper == mult && hardware_uchar_multiply()
        && unsigned_char_factors(cmp_left, cmp_right)) {
        lval->val_type = KIND_CHAR;
        lval->ltype = type_uchar;
        lval->binop = oper;
        (*oper)(lval);
        lval->val_type = KIND_INT;
        lval->ltype = type_int;
        return;
    }

    /* Two unsigned chars promote to zero-extended ints, so the low byte of
       ^, | or & is the whole 16-bit result and the high byte stays zero.
       Use the byte op and retag, the same narrow-then-extend shape as the
       unsigned-char multiply. */
    if ((oper == zand || oper == zor || oper == zxor)
        && unsigned_char_factors(cmp_left, cmp_right)
        && byte_bitwise_narrow()) {
        lval->val_type = KIND_CHAR;
        lval->ltype = type_uchar;
        lval->binop = oper;
        (*oper)(lval);
        lval->val_type = KIND_INT;
        lval->ltype = type_int;
        return;
    }

    lval->binop = oper;
    (*oper)(lval);
}

/* Unsigned char still in L, with no cast, port, far load, or bitfield
   waiting to reinterpret it. */
static int plain_uchar_byte(const LVALUE *v)
{
    if (!v || !v->ltype || v->is_const || v->ptr_type || v->cast_type)
        return 0;
    if (v->val_type != KIND_CHAR)
        return 0;
    if (v->flags & FARACC)
        return 0;
    if (v->ltype->bit_size)
        return 0;
    if (ispointer(v->ltype) || v->ltype->kind != KIND_CHAR || !v->ltype->isunsigned)
        return 0;
    if (v->symbol && (v->symbol->type == KIND_PORT8 || v->symbol->type == KIND_PORT16))
        return 0;
    return 1;
}

/* The cast operand ends at the recorded paren depth. A token between the
   parens, or a postfix on them, is parsed before docast and can read H. */
static int uchar_cast_closes(void)
{
    int depth;
    int i;

    if (!c_uchar_cast || call_nest != c_uchar_cast_call)
        return 0;
    depth = paren_nest;
    if (depth <= c_uchar_cast_paren)
        return 0;
    i = lptr;
    while (depth > c_uchar_cast_paren) {
        while (line[i] == ' ' || line[i] == '\t')
            i++;
        if (line[i] != ')')
            return 0;
        depth--;
        i++;
        while (line[i] == ' ' || line[i] == '\t')
            i++;
        if (line[i] == '+' && line[i + 1] == '+')
            return 0;
        if (line[i] == '-' && line[i + 1] == '-')
            return 0;
        if (line[i] == '[' || line[i] == '(' || line[i] == '.')
            return 0;
        if (line[i] == '-' && line[i + 1] == '>')
            return 0;
        if (depth > c_uchar_cast_paren && line[i] != ')')
            return 0;
    }
    return 1;
}

/*
 * binary plunge to lower level (for +/-)
 */

/* Struct scale wants the tag. Pointer-to-array scale wants the array. */
static Type *ptr_scale_tag(const LVALUE *lv)
{
    if (!lv || !lv->ltype || !lv->ltype->ptr)
        return NULL;
    if (lv->ptr_type == KIND_STRUCT)
        return lv->ltype->ptr->tag;
    if (lv->ptr_type == KIND_ARRAY && lv->ltype->ptr->size > 0)
        return lv->ltype->ptr;
    return NULL;
}

void plnge2b(int (*heir)(LVALUE* lval), LVALUE* lval, LVALUE* lval2, void (*oper)(LVALUE *lval))
{
    char *before, *start, *before1, *start1;
    int oldsp = Zsp;
    int lhs_val_type, rhs_val_type;
    int byte_add = 0;
    struct fold_types fold_types = {0};

    lhs_val_type = lval->val_type;
    /* An add means the recorded shift is not the whole left side. */
    clear_uchar_shift1();
    setstage(&before, &start);
    if (lval->is_const) {
        int doconst_oper = 0;
        /* constant on left not yet loaded */
        if (plnge1(heir, lval2))
            rvalue(lval2);

        rhs_val_type = lval2->val_type;
        save_integer_fold_types(lval, lval2, &fold_types);

        /* Fold a constant mixed integer/decimal addition before the integer
           staging path emits a conversion.  That path used to leave an
           unsigned long conversion in the output for a negative constant.
           Do not use this shortcut when an integer would lose bits in the
           host floating type; the exact value must then reach lowering. */
        if (lval2->is_const
            && (kind_is_decimal(lval->val_type)
                || kind_is_decimal(lval2->val_type))
            && (!lval->int_const_valid
                || !integer_constant_needs_exact(lval))) {
            if (oper == zadd)
                lval->const_val += lval2->const_val;
            else
                lval->const_val -= lval2->const_val;
            lval->hex_valid = 0;
            lval->val_type = KIND_DOUBLE;
            lval->ltype = type_double;
            clearstage(before, 0);
            Zsp = oldsp;
            return;
        }

        if (lval->ptr_type != KIND_NONE ) {
            // LHS is a constant pointer, primary is loaded with RHS, need to scale it
            scale(lval->ptr_type, ptr_scale_tag(lval),
                  lval2->ltype != NULL && lval2->ltype->isunsigned);
        } else if (lval2->ptr_type != KIND_NONE ) {
            int ival = lval->const_val;
            /* are adding lval to pointer, adjust size */
            cscale(lval2->ltype, &ival);
            lval->const_val = ival;
            lval->hex_valid = 0;
        }


        // We'll use const operator if it's add and RHS is lvalue (implicitly LHS is const since we're here)
        doconst_oper = oper == zadd && lval2->is_const == 0;
        
        if ( kind_is_decimal(lval->val_type) && lval2->is_const == 0 ) {
            if ( kind_is_decimal(lval2->val_type)) {
                // If the RHS (non constant) is a float, then use its type 
                lval->val_type = lval2->val_type;
                lval->ltype = lval2->ltype;
             }

            // Floatconstant +/- lvalue
            if ( lval2->val_type != lval->val_type ) {
                zconvert_to_decimal(lval2->val_type, lval->val_type, lval2->ltype->isunsigned);
                lval2->val_type = lval->val_type;
                lval2->ltype = lval->ltype;
            }
            doconst_oper = 0; // No const operator for double

            // This push/load/swap combo is picked up by an optimisation rule as necessary
            gen_push_float(lval2->val_type);
            load_constant(lval); // LHS is known float
            if ( oper == zsub ) {
                gen_swap_float(lval->val_type);
            }
        } else if ( kind_is_decimal(lval2->val_type) && lval2->is_const == 0 ) { 
            // Constant +/- Floatinglvalue
            doconst_oper = 0; // No const operator for double
            /* FA holds the right hand side */
            gen_push_float(lval2->val_type);  // Get RHS onto the stack

            // LHS is constant, lets load it (after converting to the right type)
            lval->val_type = lval2->val_type;
            lval->ltype = get_decimal_type(lval->val_type, lval2->ltype->isunsigned);
            load_constant(lval); 
    
            /* Subtraction isn't commutative so we need to swap over' */
            if ( oper == zsub ) {
                gen_swap_float(lval->val_type);
            }
            
        } else if (lval->val_type == KIND_LONGLONG && integer_operand(lval2)
                   && lval2->val_type != KIND_LONGLONG) {
            /* `2LL - x` for an int x. The right-hand value is already in
               the primary. A 16-bit subtract sign-extends the wrong result:
               2 - (-32768) is 32770. Widen, then push this constant. */
            zconvert_to_llong(lval2->val_type,
                              lval2->ltype->isunsigned);
            set_common_integer(lval, lval->ltype, lval2->ltype);
            doconst_oper = 0;
            if (lval->int_const_valid)
                vllongconst_tostack_exact(lval->int_const_val);
            else
                vllongconst_tostack(lval->const_val);
        } else if (lval->val_type == KIND_LONG) {
            // LongConstant +/- lvalue
            widenintegers(lval, lval2);
            if (!ispointer(lval2->ltype)) {
                lval2->val_type = KIND_LONG;
                lval2->ltype = lval2->ltype->isunsigned ? type_ulong : type_long; 
            }
            if ( doconst_oper == 0 ) {
                if (lval->int_const_valid)
                    vlongconst_tostack_exact((uint32_t)lval->int_const_val);
                else
                    vlongconst_tostack(lval->const_val);
            }
        } else {
            // LHS = integer constant, RHS = lvalue?
             if ( lval2->val_type == KIND_LONGLONG ) {
                if ( doconst_oper == 0 ) {
                    vllongconst_tostack(lval->const_val);
                }
                if (!ispointer(lval->ltype)) {
                    lval->val_type = KIND_LONGLONG;
                    lval->ltype = lval->ltype->isunsigned ? type_ulonglong : type_longlong;
                }
            } else if ( lval2->val_type == KIND_LONG ) {
                if ( doconst_oper == 0 ) {
                    if (lval->int_const_valid)
                        vlongconst_tostack_exact((uint32_t)lval->int_const_val);
                    else
                        vlongconst_tostack(lval->const_val);
                }
                if (!ispointer(lval->ltype)) {
                    lval->val_type = KIND_LONG;
                    lval->ltype = lval->ltype->isunsigned ? type_ulong : type_long;
                }
            } else {
                /* A small constant is tagged char. `1 + v` is still an
                   int, or the compare uses the constant's storage range. */
                if (!ispointer(lval->ltype) && integer_operand(lval)
                    && integer_operand(lval2))
                    set_common_integer(lval, lval->ltype, lval2->ltype);
                else if (!ispointer(lval->ltype))
                    lval->ltype = lval2->ltype->isunsigned ? type_uint : type_int;
                if ( doconst_oper == 0 ) {              
                    const2(lval->const_val);
                }
            }
        }
        if ( doconst_oper ) {
            int64_t addend;

            lval->is_const = 0;
            /* cscale wrote the byte offset into const_val. int_const_val
               is still the element count, so 2 + (int *)p must add 4.
               An integer addend keeps int_const_val: const_val is a host
               floating value and drops bits past 2^53. */
            if (lval2->ptr_type != KIND_NONE)
                addend = (int64_t)lval->const_val;
            else if (lval->int_const_valid && lval->ltype
                     && kind_is_integer(lval->ltype->kind))
                addend = integer_signed_value(lval);
            else
                addend = (int64_t)lval->const_val;
            zadd_const(lval2, addend);
            result(lval, lval2);
            return;
        }
    } else {
        /* non-constant on left - it's already loaded */
        int savesp1 = Zsp;


        setstage(&before1, &start1);
        // Get LHS onto the stack
        if (lval->val_type == KIND_CARRY) {
            gen_conv_carry2int();
            lval->val_type = lhs_val_type = KIND_INT;
            lval->ltype = type_int;
        }
        gen_push_primary(lval);

        if (plnge1(heir, lval2)) {
            /* Decide before the load. The right-hand ld h,0 is the extend
               this add can skip; the cast emits the one that remains. */
            c_skipped_uchar_extend = 0;
            if (oper == zadd && plain_uchar_byte(lval) && plain_uchar_byte(lval2)
                && uchar_cast_closes())
                c_skip_uchar_extend = 1;
            rvalue(lval2);
            c_skip_uchar_extend = 0;
            byte_add = c_skipped_uchar_extend;
            c_skipped_uchar_extend = 0;
        }

        rhs_val_type = lval2->val_type;
        if (lval2->is_const) {
            /* constant on right */
            if ( kind_is_decimal(lval2->val_type) ) { 
                clearstage(before1, 0); // Get rid of primary on the stack
                Zsp = savesp1;

                if ( !kind_is_decimal(lval->val_type)) {
                    // Force the primary register to a float
                    force(lval2->val_type, lval->val_type, NO, lval->ltype->isunsigned, 0, 0);
                    lval->val_type = lval2->val_type;
                    lval->ltype = lval2->ltype;
                } else {
                    // Make the constant the same floating type as LHS?
                    lval2->val_type = lval->val_type;
                    lval2->ltype = lval->ltype;
                }
                gen_push_float(lval->val_type);
                // Load RHS (This is a float)
                load_constant(lval2);
                // And do it
                (*oper)(lval);
                return;
            } else if ( kind_is_decimal(lval->val_type) ) { 
                /* On stack we've got the double, load the constant as a double */
                lval2->val_type = lval->val_type;
                lval2->ltype = lval->ltype;
                load_constant(lval2); 
                (*oper)(lval);
                return;
            } else {
                /* Integer lvalue +/- integer constant.
                   int_const_val still has every bit. A double cannot
                   hold a long long past 2^53, and negating that rounded
                   value turns INT64_MAX into INT64_MIN. */
                int64_t addend;

                if (lval->ptr_type != KIND_NONE ) {
                    int ival = lval2->const_val;
                    /* are adding lval2 to pointer, adjust size */
                    cscale(lval->ltype, &ival);
                    addend = ival;
                } else if (lval2->int_const_valid) {
                    addend = integer_signed_value(lval2);
                } else {
                    addend = (int64_t)lval2->const_val;
                }
                if (oper == zsub) {
                    /* addition on Z80 is cheaper than subtraction */
                    addend = (int64_t)(0 - (uint64_t)addend);
                    /* skip later diff scaling - constant can't be pointer */
                    oper = zadd;
                }
                clearstage(before1, 0);  // Clear back to just after the load of LHS
                Zsp = savesp1;
                /* Widen to the constant's type before adding. `1 + 40000L`
                   is 40001. A 16-bit add sign-extends to -25535. A pointer
                   keeps its own width, and a real int constant stays in HL. */
                if (lval->ptr_type == KIND_NONE && lval->ltype && lval2->ltype) {
                    if (lval2->val_type == KIND_LONGLONG
                        && lval->val_type != KIND_LONGLONG) {
                        zconvert_to_llong(lval->val_type,
                                          lval->ltype->isunsigned);
                        set_common_integer(lval, lval->ltype, lval2->ltype);
                    } else if (lval2->val_type == KIND_LONG
                               && lval->val_type != KIND_LONG
                               && lval->val_type != KIND_CPTR) {
                        zconvert_to_long(lval->val_type,
                                         lval->ltype->isunsigned);
                        set_common_integer(lval, lval->ltype, lval2->ltype);
                    } else if (integer_operand(lval) && integer_operand(lval2)) {
                        /* The char was extended into HL, so the add stays
                           there. The sum is an int: unsigned char 255 + 1
                           is 256, and a char tag would test the low byte. */
                        set_common_integer(lval, lval->ltype, lval2->ltype);
                    }
                }
                zadd_const(lval, addend);
            }
        } else {
            /* non-constant on both sides  */
            if (dbltest(lval, lval2)) {
                scale(lval->ptr_type, ptr_scale_tag(lval),
                      lval2->ltype != NULL && lval2->ltype->isunsigned);
            }
            if (widen_if_float(lval, lval2,operator_is_commutative(oper))) {
                /* floating point operation */
                (*oper)(lval);
                lval->is_const = 0;
                return;
            } else {
                widenintegers(lval, lval2);
                /* non-constant integer operation */
                if (lval->val_type != KIND_LONGLONG && lval->val_type != KIND_LONG && lval->val_type != KIND_CPTR)
                    zpop();
                if (dbltest(lval2, lval)) {
                    UT_string  *str;
                    utstring_new(str);
                    utstring_printf(str,"Converting integer type to pointer without cast. From ");
                    type_describe(lval->ltype, str);
                    utstring_printf(str, " to ");
                    type_describe(lval2->ltype, str);
                    warningfmt("incompatible-pointer-types","%s", utstring_body(str));
                    utstring_free(str);
                }
            }
        }
    }

    if (lval->is_const && lval2->is_const) {
        // Both operators are constant fold them
        lval->hex_valid = 0;
        restore_integer_fold_types(lval, lval2, &fold_types);
        if (lval->int_const_valid && lval2->int_const_valid
            && !kind_is_decimal(lval->val_type)
            && !kind_is_decimal(lval2->val_type)) {
            uint64_t exact_value;
            if (fold_integer_exact(lval, lval2, oper, &exact_value))
                set_exact_integer_result(lval, exact_value);
            else
                lval->int_const_valid = 0;
        } else if (oper == zadd)
            lval->const_val += lval2->const_val;
        else if (oper == zsub)
            lval->const_val -= lval2->const_val;
        else
            lval->const_val = 0;
        // Promote as necessary
        if ( kind_is_floating(lhs_val_type) || kind_is_floating(rhs_val_type) ) {
            lval->val_type = (lhs_val_type == KIND_DOUBLE || rhs_val_type == KIND_DOUBLE) ? KIND_DOUBLE : 
                             (lhs_val_type == KIND_FLOAT16 || rhs_val_type == KIND_FLOAT16) ? KIND_FLOAT16 : 
                             (lhs_val_type == KIND_ACCUM32 || rhs_val_type == KIND_ACCUM32) ? KIND_ACCUM32 : KIND_ACCUM16;
            lval->ltype = get_decimal_type(lval->val_type, 0); // TODO sign?
        }
        clearstage(before, 0);  // Wipe all of the code generated
        Zsp = oldsp;
    } else if (lval2->is_const == 0) {
        /* right operand not constant */
        lval->is_const = 0;
        if (byte_add) {
            /* E and L hold the two unsigned bytes. H is the address byte
               from the load. The unsigned-char cast clears it. */
            ol("ld\ta,e");
            ol("add\ta,l");
            ol("ld\tl,a");
        } else
            (*oper)(lval);
    }

    
    /* Pointer minus pointer is an integer. Adding two pointers is not
       the wide-string address either. An integer offset keeps it. */
    if (lval->ptr_type && lval2->ptr_type) {
        lval->wide_lit = 0;
        lval->wide_conv = 0;
        lval->wide_elem = 0;
    }

    if (oper == zsub && lval->ptr_type) {
        if (lval->ptr_type == KIND_INT && lval2->ptr_type == KIND_INT) {
            scale_ptr_diff(lval,2);  /* Divide by two */
        } else if (lval->ptr_type == KIND_PTR && lval2->ptr_type == KIND_PTR) {
            scale_ptr_diff(lval,2);  /* Divide by two */
        } else if (lval->ptr_type == KIND_CPTR && lval2->ptr_type == KIND_CPTR) {
            scale_ptr_diff(lval,3);
        } else if (lval->ptr_type == KIND_LONG && lval2->ptr_type == KIND_LONG) {
            scale_ptr_diff(lval,4); /* div by 4 */
       } else if (lval->ptr_type == KIND_ACCUM32 && lval2->ptr_type == KIND_ACCUM32) {
            scale_ptr_diff(lval,4); /* div by 4 */
        } else if (lval->ptr_type == KIND_FLOAT16 && lval2->ptr_type == KIND_FLOAT16) {
            scale_ptr_diff(lval,2); /* div by 2 */
       } else if (lval->ptr_type == KIND_ACCUM16 && lval2->ptr_type == KIND_ACCUM16) {
            scale_ptr_diff(lval,2); /* div by 2 */
        } else if (lval->ptr_type == KIND_DOUBLE && lval2->ptr_type == KIND_DOUBLE) {
            scale_ptr_diff(lval,c_fp_size); /* div by 6 */
        } else if (lval->ptr_type == KIND_ARRAY && lval2->ptr_type == KIND_ARRAY) {
            /* A folded difference retags the left side as int. The right
               side still carries the array. */
            Type *at = NULL;
            if (lval->ltype && lval->ltype->ptr && lval->ltype->ptr->kind == KIND_ARRAY)
                at = lval->ltype->ptr;
            else if (lval2->ltype && lval2->ltype->ptr)
                at = lval2->ltype->ptr;
            scale_ptr_diff(lval, (at && at->size > 0) ? at->size : 1);
        } else if (lval->ptr_type == KIND_STRUCT && lval2->ptr_type == KIND_STRUCT) {
            /* A folded difference retags the left side as int. The right
               side still carries the struct, so the size is still there. */
            Type *st = (lval->ltype && lval->ltype->ptr) ? lval->ltype : lval2->ltype;
            int sz = (st && st->ptr && st->ptr->tag) ? st->ptr->tag->size : 1;
            scale_ptr_diff(lval, sz);
        } else if (lval->ptr_type == KIND_CHAR && lval2->ptr_type == KIND_CHAR ) {
            /* Difference is already in bytes. */
        } else if (lval->ptr_type && lval2->ptr_type && lval->ptr_type != lval2->ptr_type ) {
            UT_string  *str;
            utstring_new(str);
            utstring_printf(str,"Pointer arithmetic with non-matching types: ");
            type_describe(lval->ltype, str);
            utstring_printf(str, " - ");
            type_describe(lval2->ltype, str);
            warningfmt("incompatible-pointer-types","%s", utstring_body(str));
            utstring_free(str);
        }
    } else if ( oper == zadd && lval->ptr_type && lval2->ptr_type ) {
        UT_string  *str;
        utstring_new(str);
        utstring_printf(str,"Pointer addition: ");
        type_describe(lval->ltype, str);
        utstring_printf(str, " + ");
        type_describe(lval2->ltype, str);
        utstring_printf(str, " is invalid");
        errorfmt("%s", 1, utstring_body(str));
        utstring_free(str);
    }
    result(lval, lval2);
}
