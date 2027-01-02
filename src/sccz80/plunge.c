/*
 *      Small C+ Compiler
 *
 *      Plunging routines
 *
 *      $Id: plunge.c,v 1.12 2016-03-29 13:39:44 dom Exp $
 */

#include "ccdefs.h"
#include <limits.h>

/*
 * skim over text adjoining || and && operators
 */
int skim(char* opstr, void (*testfuncz)(LVALUE* lval, int label), void (*testfuncq)(int label), int dropval, int endval, int (*heir)(LVALUE* lval), LVALUE* lval)
{
    int droplab, endlab, hits, k;
    int continues;
    int all_const = 1;
    int operand_side_effects = 0;
    int const_result = opstr[0] == '&' ? 1 : 0;
    int saved_uchar = c_uchar_cast;

    hits = 0;
    while (1) {
        k = plnge1(heir, lval);
        if (k == 0 && lval->is_const) {
            int value = lval->const_val != 0;
            if (opstr[0] == '&')
                const_result = const_result && value;
            else
                const_result = const_result || value;
        } else {
            all_const = 0;
        }
        continues = streq(line + lptr, opstr) == 2;
        if (!continues && !hits) {
            c_uchar_cast = saved_uchar;
            return k;
        }
        if (continues) {
            inbyte();
            inbyte();
            /* A later &&/|| operand is tested, not truncated. 200+56 is
               true as an int and false once the low byte is kept. */
            c_uchar_cast = 0;
            if (hits == 0) {
                hits = 1;
                droplab = getlabel();
            }
        }
        dropout(k, testfuncz, testfuncq, droplab, lval);
        /* dropout() calls rvalue(), which marks a volatile read;
           a later operand resets the LVALUE flag. */
        operand_side_effects |= lval->has_side_effect;
        if (continues)
            continue;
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
        /* An earlier operand's effect is part of this chain's
           evaluation even though the last operand's parse reset
           the flag. */
        lval->has_side_effect |= operand_side_effects;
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
        return (0);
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
        else if (oper == asl || oper == asr) {
            /* A negative count is undefined. Saturate it like a count
               past the host fold width, and do not shift by it here. */
            if (sr < 0 || r >= 64) {
                if (oper == asr && !unsigned_op && sl < 0)
                    *result = UINT64_MAX;
                else
                    *result = 0;
            } else if (oper == asl)
                *result = l << (unsigned)r;
            else if (unsigned_op)
                *result = l >> (unsigned)r;
            else
                *result = (uint64_t)(sl >> (unsigned)r);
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
           element count. Pointer minus integer stays a pointer, so a
           second step still scales. Masking a difference to the pointer
           width loses the sign before scale_ptr_diff divides.
           (int *)0 - (int *)10 is -5, not 32763. */
        if (operator_is_comparison(oper)
            || (oper == zsub && left->ptr_type && right->ptr_type))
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
        /* A host shift masks the count to 6 bits. A negative count is
           undefined. The runtime shifts a count at or above the width,
           or a negative count, out of the value: 0, or -1 when a signed
           right shift sign-fills. */
        if (sr < 0 || (uint64_t)sr >= (uint64_t)width) {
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

    savesp = Zsp;
    setstage(&before, &start);
    if (lval->is_const) {
        /* constant on left not loaded yet */
        lval1_wasconst = 1;

        /* Get RHS */
        if (plnge1(heir, lval2))
            rvalue(lval2);
        /* The right operand's evaluation is part of this result. */
        lval->has_side_effect |= lval2->has_side_effect;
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

            /* The right-hand value is already in the primary. A long long
               there is 8 bytes, and widenintegers would pop a left-hand
               slot that has not been pushed. Push this constant at the
               same width: 1L < x and 1UL << n. */
            if (lval2->val_type == KIND_LONGLONG) {
                if (plain)
                    set_common_integer(lval, lval->ltype, lval2->ltype);
                else {
                    lval->val_type = KIND_LONGLONG;
                    lval->ltype = (lval->ltype->isunsigned || (lval2->ltype && lval2->ltype->isunsigned))
                        ? type_ulonglong : type_longlong;
                }
                lval2->val_type = lval->val_type;
                lval2->ltype = lval->ltype;
                if (lval->int_const_valid)
                    vllongconst_tostack_exact(lval->int_const_val);
                else
                    vllongconst_tostack(lval->const_val);
            } else {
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
            }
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
                    /* The primary already holds the right-hand value. Push
                       the left constant. A pointer-typed left is not an
                       integer operand, so the common-width path above does
                       not run. int_const_val is the widened left. */
                    if (lval->int_const_valid)
                        vllongconst_tostack_exact(lval->int_const_val);
                    else
                        vllongconst_tostack(lval->const_val);
                    lval->val_type = KIND_LONGLONG;
                    lval->ltype = lval->ltype->isunsigned ? type_ulonglong : type_longlong;
                }
            } else if ( lval2->val_type == KIND_LONG ) {
                /* The primary already holds the right-hand value. Push
                   the left constant. A non-constant right still carries
                   int_const_valid from a constant operand (`i & 31u`);
                   that value is the mask, not the shifted primary.
                   int_const_val is sign-extended, so the low 32 bits
                   are the widened left. */
                if (lval->int_const_valid)
                    vlongconst_tostack_exact((uint32_t)lval->int_const_val);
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
        /* The right operand's evaluation is part of this result. */
        lval->has_side_effect |= lval2->has_side_effect;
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
            /* cmp_left is the operand type before the common type replaces
               it. The fold has to use the range that type occupies after
               conversion, including long. */
            if (cmp_left && kind_is_integer(cmp_left->kind))
                always = check_range(lval2, cmp_left);
            lval2->binop = NULL;

            if ( always != -1 ) {
                warningfmt("limited-range", "Due to limited range of data type, expression is always %s", always ? "true" : "false");
                /* The operand's evaluation emitted a call, a store or an
                   increment, staged before this plunge's stage point, or
                   reads through a volatile type, which a consumer must
                   not truncate away. Marking the result constant makes a
                   consumer truncate back past that code and the effect
                   is lost. 80cc makes the same check with
                   is_side_effect_free and only then replaces the node;
                   the warning fires either way. Keep the runtime
                   comparison below, which evaluates the operand. A
                   volatile left type is the same discipline: the read
                   is observable, so the comparison must run. cmp_left
                   is the left type snapshotted above before the common
                   type replaces it; the reflected form (constant on
                   the left) is handled earlier and never enters this
                   constant-right fold, since its right operand is not
                   constant, and a constant right operand is never
                   side-effecting. The NULL guard below is a backstop;
                   lval2's flag keeps that orientation safe explicitly
                   if it is ever enabled. */
                if ( !lval->has_side_effect && !lval2->has_side_effect
                     && !(cmp_left && cmp_left->isvolatile) ) {
                    /* The load of the operand is staged. Leaving it pushed
                       corrupts the next call. The result is the comparison,
                       an int 0 or 1. */
                    clearstage(before, 0);
                    Zsp = savesp;
                    lval->binop = NULL;
                    lval->is_const = 1;
                    lval->val_type = KIND_INT;
                    lval->ltype = type_int;
                    set_exact_integer_result(lval, (uint64_t)always);
                    return;
                }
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

/* Reflected pointer add: an integer offset on the left and a pointer on
   the right. A char pointer already steps by one byte. */
static int reflected_scale(const LVALUE *lval, const LVALUE *lval2,
                           void (*oper)(LVALUE *lval))
{
    return oper == zadd
        && lval->ptr_type == KIND_NONE
        && lval2->ptr_type != KIND_NONE
        && lval2->ptr_type != KIND_CHAR
        && lval2->val_type != KIND_CPTR;
}

/* Multiply the secondary register by the pointer element size for a
   reflected pointer add. plnge2b calls this only for an int-width left
   offset (popped); wider offsets keep the pre-existing behaviour. */
static void scale_secondary(Kind type, Type *tag, int is_unsigned)
{
    if (IS_GBZ80()) {
        ol("push\thl");
        ol("ld\tl,e");
        ol("ld\th,d");
        ol("pop\tde");
    } else {
        ol("ex\tde,hl");
    }
    scale(type, tag, is_unsigned);
    if (IS_GBZ80()) {
        ol("push\thl");
        ol("ld\tl,e");
        ol("ld\th,d");
        ol("pop\tde");
    } else {
        ol("ex\tde,hl");
    }
}

/* A named array is already an address. A row, m[i] or *(m + i), is an
   array whose ptr_type was cleared, so + n stepped by bytes and a
   difference was left in bytes. Give it the element kind. Leave ltype
   as the array: cscale then uses size/len, the element, and a
   pointer-to-array keeps its whole-row step. */
static void decay_array(LVALUE *lval)
{
    if (!lval->ltype || lval->ltype->kind != KIND_ARRAY || !lval->ltype->ptr)
        return;
    if (lval->ptr_type == KIND_NONE) {
        lval->ptr_type = lval->ltype->ptr->kind;
        lval->val_type = KIND_PTR;
    }
    if (lval->flags & FARACC)
        lval->val_type = KIND_CPTR;
}

/* Fold reads int_const_val. scale() is wiped by clearstage, and cscale
   into const_val alone leaves the element count. Multiply the signed
   count by the step cscale uses for every other pointer add, and write
   both fields. Both pointers are a difference, already in bytes. A
   step of 1, or a non-positive step, stays a byte offset. */
static void scale_folded_pointer_offset(LVALUE *ptr, LVALUE *offset)
{
    int step;
    uint64_t scaled;

    if (!ptr || !offset || !ptr->ltype || !offset->int_const_valid)
        return;
    if (ptr->ptr_type == KIND_NONE || offset->ptr_type != KIND_NONE)
        return;
    step = 1;
    cscale(ptr->ltype, &step);
    if (step <= 1)
        return;
    /* Multiply in unsigned. A signed host multiply of a large index is
       undefined, and saturating would change the address. The product
       wraps, and the low bits are what the target adds. */
    scaled = (uint64_t)integer_signed_value(offset) * (uint64_t)step;
    offset->int_const_val = scaled;
    offset->const_val = (zdouble)(int64_t)scaled;
    offset->hex_valid = 0;
    /* The count is promoted before it is scaled. Fold then masks by
       ltype, so a narrow cast would cut the product back: (unsigned char)200
       steps an int * by 400, and (signed char)-100 by -200. A long count
       is already wider than int and stays that wide. */
    if (offset->ltype && kind_is_integer(offset->ltype->kind)) {
        int width, uns;
        int cur = offset->ltype->size > 0 ? offset->ltype->size * 8 : 64;

        promoted_integer(offset->ltype, &width, &uns);
        if (width > cur && width <= 16) {
            offset->ltype = uns ? type_uint : type_int;
            offset->val_type = KIND_INT;
        }
    }
}

/* A far add or subtract is the 32-bit long operation. Carry out of the
   24 value bits lands in D. D is padding, so a far sum reads with D
   clear. Pointer difference keeps D: those bits are the result.
   The sum sits in the primary either way round. A reflected add has
   the far pointer as the other operand. A constant folded in the host
   is not sitting in the registers. */
static void mask_far_sum_pad(LVALUE *primary, LVALUE *other)
{
    int primary_far;
    int other_far;

    if (!primary)
        return;
    if (primary->ptr_type && other && other->ptr_type)
        return;
    primary_far = primary->val_type == KIND_CPTR && primary->ptr_type;
    other_far = other && other->val_type == KIND_CPTR && other->ptr_type;
    if (primary_far || other_far)
        ol("ld\td,0");
}

/* Pointer +/- long long is a 64-bit add. The sum is in __i64_acc.
   A near pointer is then read from HL, a far pointer from DEHL. */
static void reclaim_llong_pointer(LVALUE *lval, Kind width)
{
    int far = (width == KIND_CPTR);

    force(far ? KIND_CPTR : KIND_INT, KIND_LONGLONG, 1, 1, 0, 0);
    lval->val_type = width;
}

void plnge2b(int (*heir)(LVALUE* lval), LVALUE* lval, LVALUE* lval2, void (*oper)(LVALUE *lval))
{
    char *before, *start, *before1, *start1;
    int oldsp = Zsp;
    int lhs_val_type, rhs_val_type;
    int byte_add = 0;
    int saved_left_ptr = 0;
    Kind saved_ptr_width = KIND_NONE;
    LVALUE saved_ptr = {0};
    struct fold_types fold_types = {0};

    decay_array(lval);
    lhs_val_type = lval->val_type;
    setstage(&before, &start);
    if (lval->is_const) {
        int doconst_oper = 0;
        /* constant on left not yet loaded */
        if (plnge1(heir, lval2))
            rvalue(lval2);
        decay_array(lval2);
        /* The right operand's evaluation is part of this result. */
        lval->has_side_effect |= lval2->has_side_effect;
        /* A comparison leaves its result in the carry, with the raw
           operand bytes still in the primary. The paths below consume
           the right value in place (zadd_const, the generic subtract,
           a conversion), so turn the flag into its 0/1 integer first,
           exactly as widenintegers does for the two-operand tail. The
           non-constant-left branch already converts a carry left value
           at its top, and plnge2a reaches widenintegers before its
           constant section; this branch was the one gap. */
        if (lval2->val_type == KIND_CARRY) {
            gen_conv_carry2int();
            lval2->val_type = KIND_INT;
            lval2->ltype = type_int;
        }

        rhs_val_type = lval2->val_type;
        save_integer_fold_types(lval, lval2, &fold_types);

        /* Fold a constant mixed integer/decimal addition before the integer
           staging path emits a conversion. The integer staging path would
           leave an unsigned long conversion in the output for a negative
           constant. Do not use this shortcut when an integer would lose bits
           in the host floating type; the exact value must then reach
           lowering. */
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
            /* Constant pointer +/- integer. scale() shifts HL. A long long
               offset lives in the 64-bit accumulator, so multiply that. */
            if (lval2->val_type == KIND_LONGLONG && integer_operand(lval2)) {
                int step = 1;

                cscale(lval->ltype, &step);
                if (step > 1)
                    mult_const(lval2, step);
            } else {
                scale(lval->ptr_type, ptr_scale_tag(lval),
                      lval2->ltype != NULL && lval2->ltype->isunsigned);
            }
        } else if (lval2->ptr_type != KIND_NONE ) {
            int ival = lval->const_val;
            /* are adding lval to pointer, adjust size */
            cscale(lval2->ltype, &ival);
            lval->const_val = ival;
            lval->hex_valid = 0;
        }

        /* Constant pointer +/- a non-constant integer. The offset is
           already scaled in the primary. A subtract must not push the
           pointer: that push is the pointer width, and a long or long
           long offset is wider, so the subtract reads the wrong half
           and the extra words leak into the next call. Negate and add
           the pointer bits at the offset's width instead. */
        if (lval->ptr_type != KIND_NONE && lval2->is_const == 0
            && integer_operand(lval2)) {
            int64_t bits;

            /* A far pointer is 24 bits in DEHL. A 16-bit add leaves E
               untouched, so the constant's high byte never reaches
               the sum. Widen the offset first, then add. */
            if (lval->val_type == KIND_CPTR
                && lval2->val_type != KIND_CPTR
                && lval2->val_type != KIND_LONG
                && lval2->val_type != KIND_LONGLONG) {
                zconvert_to_long(lval2->val_type,
                                 lval2->ltype != NULL && lval2->ltype->isunsigned);
                lval2->val_type = KIND_LONG;
            }
            if (oper == zsub)
                neg(lval2);
            if (lval->int_const_valid)
                bits = (int64_t)lval->int_const_val;
            else
                bits = (int64_t)lval->const_val;
            zadd_const(lval2, bits);
            if (lval2->val_type == KIND_LONGLONG) {
                /* The sum sits in the 64-bit accumulator. The pointer
                   result is the low address bits, back in DEHL. */
                force(KIND_INT, KIND_LONGLONG,
                      lval->ltype && lval->ltype->isunsigned,
                      lval2->ltype && lval2->ltype->isunsigned, 0, 0);
            }
            lval->is_const = 0;
            mask_far_sum_pad(lval, lval2);
            return;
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
            /* Long constant +/- a value already in the primary. A long long
               primary is 8 bytes. widenintegers would pop a left-hand slot
               that has not been pushed, then a 32-bit push leaves the add
               looking at the high half. */
            if (lval2->val_type == KIND_LONGLONG && integer_operand(lval2)) {
                set_common_integer(lval, lval->ltype, lval2->ltype);
                lval2->val_type = lval->val_type;
                lval2->ltype = lval->ltype;
                if ( doconst_oper == 0 ) {
                    if (lval->int_const_valid)
                        vllongconst_tostack_exact(lval->int_const_val);
                    else
                        vllongconst_tostack(lval->const_val);
                }
            } else {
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
            mask_far_sum_pad(lval2, lval);
            result(lval, lval2);
            return;
        }
    } else {
        /* non-constant on left - it's already loaded */
        int savesp1 = Zsp;

        /* A comparison left value is only the carry flag, with the raw
           operand bytes still in the primary. Convert it before the
           stage point: the constant-on-right path clears back to
           before1 and would otherwise erase the conversion, leaving
           the raw byte for the add. plnge2a protects its conversion
           the same way, by re-marking the stage after emitting it. */
        if (lval->val_type == KIND_CARRY) {
            gen_conv_carry2int();
            lval->val_type = lhs_val_type = KIND_INT;
            lval->ltype = type_int;
        }
        setstage(&before1, &start1);
        // Get LHS onto the stack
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
        decay_array(lval2);

        /* The right operand's evaluation is part of this result. */
        lval->has_side_effect |= lval2->has_side_effect;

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
                int scale_left = reflected_scale(lval, lval2, oper);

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
                if (scale_left)
                    scale(lval2->ptr_type, ptr_scale_tag(lval2),
                          lval->ltype != NULL && lval->ltype->isunsigned);
                zadd_const(lval, addend);
            }
        } else {
            /* non-constant on both sides  */
            /* A comparison result is the carry flag with the operand bytes
               still in the primary. Convert it before pointer scaling, or
               scale() reads the operand and widenintegers() overwrites the
               product without the element step. */
            if ((lval->ptr_type != KIND_NONE || lval2->ptr_type != KIND_NONE)
                && lval2->val_type == KIND_CARRY) {
                gen_conv_carry2int();
                lval2->val_type = KIND_INT;
                lval2->ltype = type_int;
            }
            if (dbltest(lval, lval2)) {
                /* The offset is in the primary. scale() shifts HL, which
                   is the whole offset only when that offset is an int.
                   A long or long long is multiplied at its own width. */
                if (lval2->val_type == KIND_LONG || lval2->val_type == KIND_LONGLONG) {
                    int step = 1;

                    cscale(lval->ltype, &step);
                    if (step > 1)
                        mult_const(lval2, step);
                } else {
                    scale(lval->ptr_type, ptr_scale_tag(lval),
                          lval2->ltype != NULL && lval2->ltype->isunsigned);
                }
            }
            if (widen_if_float(lval, lval2,operator_is_commutative(oper))) {
                /* floating point operation */
                (*oper)(lval);
                lval->is_const = 0;
                return;
            } else {
                int popped = 0;

                /* integer + pointer, offset wider than an int. The offset
                   is still the stacked left value. A near pointer is in
                   HL and a far pointer is in DEHL. */
                if (oper == zadd
                    && lval->ptr_type == KIND_NONE
                    && lval2->ptr_type != KIND_NONE
                    && (lval->val_type == KIND_LONG || lval->val_type == KIND_LONGLONG)) {
                    int step = 1;

                    cscale(lval2->ltype, &step);
                    scale_stacked_offset(lval, step, lval2->val_type == KIND_CPTR);
                }
                /* widenintegers retags the pointer as long long. The
                   address type is restored once the sum is back in HL. */
                if (lval->ptr_type != KIND_NONE && lval2->ptr_type == KIND_NONE
                    && (lval->val_type == KIND_LONGLONG
                        || lval2->val_type == KIND_LONGLONG)) {
                    saved_left_ptr = 1;
                    saved_ptr = *lval;
                    saved_ptr_width = lval->val_type;
                }
                widenintegers(lval, lval2);
                /* non-constant integer operation */
                if (lval->val_type != KIND_LONGLONG && lval->val_type != KIND_LONG && lval->val_type != KIND_CPTR) {
                    zpop();
                    popped = 1;
                }
                /* integer + pointer: the left offset is in DE, the right
                   pointer is in HL. An int-width offset is scaled here.
                   A long or long long was scaled before it was widened. */
                if (popped && reflected_scale(lval, lval2, oper))
                    scale_secondary(lval2->ptr_type, ptr_scale_tag(lval2),
                                    lval->ltype != NULL && lval->ltype->isunsigned);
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

            /* Add and subtract only. A compare or a bitwise op keeps
               the integer bits: `(int *)0x4002 == 0x4002` stays equal. */
            if (oper == zadd || oper == zsub) {
                if (lval->ptr_type != KIND_NONE && lval2->ptr_type == KIND_NONE)
                    scale_folded_pointer_offset(lval, lval2);
                else if (lval2->ptr_type != KIND_NONE && lval->ptr_type == KIND_NONE)
                    scale_folded_pointer_offset(lval2, lval);
            }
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
    /* Not on a fully folded constant: clearstage already dropped the
       code, and ld d,0 would be a stray instruction. */
    if (!(lval->is_const && lval2->is_const)
        && (oper == zadd || oper == zsub)
        && lval->val_type == KIND_LONGLONG
        && ((lval->ptr_type != KIND_NONE) != (lval2->ptr_type != KIND_NONE))) {
        Kind width = KIND_PTR;

        if (lval->ptr_type != KIND_NONE)
            width = saved_left_ptr ? saved_ptr_width : KIND_PTR;
        else if (lval2->val_type == KIND_CPTR || lval2->val_type == KIND_PTR)
            width = lval2->val_type;
        reclaim_llong_pointer(lval, width);
    }
    if (!(lval->is_const && lval2->is_const)
        && (oper == zadd || oper == zsub))
        mask_far_sum_pad(lval, lval2);
    if (saved_left_ptr) {
        lval->symbol = saved_ptr.symbol;
        lval->ltype = saved_ptr.ltype;
        lval->indirect_kind = saved_ptr.indirect_kind;
        lval->ptr_type = saved_ptr.ptr_type;
        lval->flags = saved_ptr.flags;
        lval->wide_lit = saved_ptr.wide_lit;
        lval->wide_conv = saved_ptr.wide_conv;
        lval->wide_elem = saved_ptr.wide_elem;
    }
    result(lval, lval2);
}
