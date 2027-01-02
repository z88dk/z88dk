/*
 *      Small C+ Compiler
 *      Split into parts djm 3/3/99
 *
 *      This part contains various routines to deal with constants
 *      and also finds variable names in the hash tables
 *
 *      $Id: primary.c,v 1.27 2016-11-25 19:46:20 dom Exp $
 */

#include "ccdefs.h"

static zdouble   CalcStand(Kind left_kind, zdouble left, void (*oper)(LVALUE *), zdouble right);
static void     nstep(LVALUE *lval, int n, void (*unstep)(LVALUE *lval));
static void     store(LVALUE *lval);
static void     diagnose_const_modify(LVALUE *lval);
static void     save_stacked_pointer(LVALUE *lval);

int primary(LVALUE* lval)
{
    char sname[NAMESIZE];
    SYMBOL* ptr;
    int k;

    if (cmatch('(')) {
        int   pure = 1;
        int   operand_side_effects = 0;
        char *before, *start;

        enter_paren_nest();
        /* A parenthesis hides the comma from the caller. The caller
           drops a constant result, and that drop took the earlier
           operand with it. (i++, 7) must increment. (1, 2) stays 2.
           It also hides an address step: (1 - 1) is one operand. */
        {
        int saved_term = c_addroff_term;

        c_addroff_term = 0;
        for (;;) {
            int more;

            setstage(&before, &start);
            k = heir1(lval);
            more = cmatch(',');
            /* A discarded operand is not an lvalue conversion, but a
               volatile lvalue still has to be read. Emit that load
               before the next operand replaces the primary. */
            if (more && k && lval->ltype && lval->ltype->isvolatile)
                rvalue(lval);
            /* rvalue() marks a volatile read; a later operand resets
               the LVALUE flag, so accumulate after that load. */
            operand_side_effects |= lval->has_side_effect;
            if (!more)
                break;
            if (lval->is_const) {
                if (before)
                    clearstage(before, NULL);
            } else
                pure = 0;
        }
        needchar(')');
        if (!pure) {
            lval->is_const = 0;
            lval->int_const_valid = 0;
        }
        /* The last operand's parse reset the flag an earlier operand
           set; the comma's value carries every operand's evaluation. */
        if (operand_side_effects)
            lval->has_side_effect = 1;
        c_addroff_term = saved_term;
        }
        leave_paren_nest();
        return k;
    }

    memset(lval, 0, sizeof(LVALUE));

    /* L'...' and L"..." are literals. symname() would take the L. */
    blanks();
    if (ch() == 'L' && (nch() == '\'' || nch() == '"')) {
        if (constant(lval) == 0) {
            errorfmt("Invalid expression", 0);
            vconst(0);
        }
        lval->symbol = NULL;
        lval->indirect_kind = KIND_NONE;
        return 0;
    }

    if (symname(sname)) {
        if (strcmp(sname, "sizeof") == 0) {
            size_of(lval);
            return (0);
        } else if (strcmp(sname, "_Generic") == 0 && rcmatch('(')) {
            /* '(' keeps the selection operator. A variable of this name
               stays an ordinary primary. */
            return generic_selection(lval);
        } else if ( strcmp(sname, "__builtin_offsetof") == 0 ) {
            offset_of(lval);
            return(0);
        } else if (strcmp(sname, "nullptr") == 0 &&
                   !findloc(sname) && !findstc(sname) && !findglb(sname)) {
            /* C23 nullptr (N3042). Same model as 80cc: a null void pointer,
               not a distinct type. A declared object of this name keeps it.
               val_type stays an int so a constant 0 is loaded with vconst. */
            lval->const_val = 0;
            lval->is_const = 1;
            lval->int_const_valid = 1;
            lval->int_const_val = 0;
            lval->ltype = make_pointer(type_void);
            /* Leave ptr_type unset. A constant with no ptr_type is the null
               pointer constant, so `fp == nullptr` does not warn the way a
               pointer-to-void compared with a function pointer would.
               ltype stays void * so the value assigns to any pointer. */
            lval->ptr_type = KIND_NONE;
            lval->val_type = KIND_INT;
            lval->flags = FLAGS_NONE;
            vconst(0);
            return 0;
        } else if ((ptr = findloc(sname))) {
            if (ptr->storage == TYPDEF) {
                errorfmt("Typedef '%s' is not a variable", 0, sname);
                lval->ltype = type_int;
                lval->val_type = KIND_INT;
                lval->indirect_kind = KIND_INT;
                lval->is_const = 1;
                lval->const_val = 0;
                lval->int_const_valid = 1;
                lval->int_const_val = 0;
                vconst(0);
                return 0;
            }
            /* An enumerator is a constant, not a stack slot. The same
               check on a global is below. */
            if (ptr->ctype && ptr->ctype->kind == KIND_ENUM) {
                lval->symbol = NULL;
                lval->ltype = type_int;
                lval->val_type = KIND_INT;
                lval->indirect_kind = KIND_NONE;
                lval->is_const = 1;
                lval->const_val = ptr->size;
                lval->int_const_valid = 1;
                lval->int_const_val = (uint64_t)(int64_t)ptr->size;
                lval->flags = FLAGS_NONE;
                return 0;
            }
            /* A block-scope extern is not a stack slot. offset.p is the
               file-scope object. getloc would read the automatic this
               declaration hides. */
            if (ptr->storage != STKLOC) {
                if (ptr->offset.p != NULL)
                    ptr = ptr->offset.p;
                goto primary_file_object;
            }
            lval->base_offset = getloc(ptr, 0);
            lval->offset = 0;
            lval->symbol = ptr;
            lval->ltype = ptr->ctype;
            lval->val_type = lval->indirect_kind = ptr->type;
            lval->flags = ptr->flags;
            lval->ptr_type = KIND_NONE;
            if ( ispointer(lval->ltype) ) {
                lval->ptr_type = ptr->ctype->ptr->kind;
                /* djm long pointers */
                lval->indirect_kind = lval->val_type = lval->ltype->kind;
            }
            
            if ( lval->ltype->kind == KIND_ARRAY || lval->ltype->kind == KIND_STRUCT ) {
                /* djm pointer? */
                lval->ptr_type = lval->ltype->kind == KIND_ARRAY ? lval->ltype->ptr->kind : ptr->type;
                lval->val_type = KIND_PTR;
                return (0);
            } else
                return (1);
        }
        /* djm search for local statics */
        ptr = findstc(sname);
        if (!ptr)
            ptr = findglb(sname);
primary_file_object:
        if (ptr && ptr->ctype ) {
            if (ptr->ctype->kind != KIND_FUNC && !(ptr->ctype->kind == KIND_PTR && ptr->ctype->ptr->kind == KIND_FUNC) ) {
                if (ptr->ident == ID_ENUM)
                    errorfmt("Unknown symbol: %s", 1, sname);
                if (ptr->ctype->kind == KIND_ENUM) {
                    lval->symbol = NULL;
                    lval->ltype = type_int;
                    lval->val_type = KIND_INT;
                    lval->indirect_kind = KIND_NONE;
                    lval->is_const = 1;
                    lval->const_val = ptr->size;
                    lval->int_const_valid = 1;
                    lval->int_const_val = (uint64_t)(int64_t)ptr->size;
                    lval->flags = FLAGS_NONE;
                    return (0);
                }
                lval->symbol = ptr;
                lval->ltype = ptr->ctype;
                lval->indirect_kind = KIND_NONE;
                lval->val_type = ptr->ctype->kind;
                lval->flags = ptr->flags;
                if ( ispointer(lval->ltype) ) {
                    lval->ptr_type = ptr->ctype->ptr->kind;
                }
                if (lval->ltype->kind != KIND_ARRAY && lval->ltype->kind != KIND_STRUCT ) {
                    return (1);
                }
                /* Handle arrays... */
                emit_implicit_func(ptr);
                gen_address(ptr);
                /* djm sommat here about pointer types? */
                lval->indirect_kind = lval->ptr_type = ptr->type;
                if ( ptr->ctype->flags & FARACC ) { lval->flags |= FARACC; }
                if ( ispointer(lval->ltype) || lval->ltype->kind == KIND_ARRAY ) {
                    lval->ptr_type = lval->ltype->ptr->kind;
                }
                return (0);
            } else {
                lval->symbol = ptr;
                lval->ltype = ptr->ctype;
                lval->val_type = KIND_INT;
                lval->ptr_type = KIND_NONE;
                lval->indirect_kind = KIND_NONE;
                return 1;
            }
        } else {
            /* Check to see if we have a right bracket, if we don't assume
             * it's a function then we can break an awful lot of code, do it
             * this way and it's safer... we're not GNU after all!
             */
            if (!rcmatch('(')) {
                errorfmt("Unknown symbol: %s", 1, sname);
                lval->symbol = addglb(sname, type_int, ID_VARIABLE, KIND_INT, 0, EXTERNAL);
                lval->ltype = type_int;
                lval->val_type = KIND_INT;
                lval->ptr_type = KIND_NONE;
                lval->indirect_kind = KIND_NONE;
	            return(1);
            } else {
                /* assume it's a function we haven't seen yet */
                /* NB value set to 0 */
                warningfmt("implicit-function-definition", "Implicit definition of function '%s' it will return an int. Prototype it explicitly if this is not what you want.", sname);
                ptr = addglb(sname, default_function(sname), 0, KIND_INT, 0, STATIK);
                ptr->size = 0;
                /* Not a prototype. A later explicit declaration or definition
                   supplies the calling convention. Already-emitted calls keep
                   the default that was used here. */
                ptr->implicit_decl = 1;
            }
        }
        lval->symbol = ptr;
        lval->ltype = ptr->ctype;
        lval->indirect_kind = KIND_NONE;
        lval->val_type = ptr->type ; /* Null function, always int */
        lval->flags = ptr->flags;
        return (0);
    }
    if (constant(lval)) {
        // lval->ltype is set by constant()
        lval->symbol = NULL;
        lval->indirect_kind = KIND_NONE;
        return (0);
    } else {
        errorfmt("Invalid expression", 0);
        vconst(0);
        junk();
        return (0);
    }
}


/* INT64_MIN / -1 does not fit in a signed 64-bit result. The host
   divide traps on x86. Signed overflow wraps: the quotient is the
   minimum and the remainder is 0. A narrower minimum still divides,
   so INT32_MIN / -1 stays +2147483648. */
uint64_t signed_div_mod(int is_mod, int64_t left, int64_t right)
{
    if (left == INT64_MIN && right == -1)
        return is_mod ? 0 : (uint64_t)INT64_MIN;
    if (is_mod)
        return (uint64_t)(left % right);
    return (uint64_t)(left / right);
}

/*
 * calculate constant expression (signed values)
 */
zdouble calc(
    Kind   left_kind,
    zdouble left,
    void (*oper)(LVALUE *),
    Kind   right_kind,
    zdouble right, int is16bit)
{
    if ( !kind_is_decimal(left_kind) && !kind_is_decimal(right_kind)) {
        left = truncl(left);
        right = truncl(right);
    }
    /* C90 has no % for a floating operand. The runtime path rejects it too. */
    if (oper == zmod && (kind_is_decimal(left_kind) || kind_is_decimal(right_kind))) {
        errorfmt("Cannot apply operator %% to floating point", 1);
        return 0;
    }
    if ((oper == zdiv || oper == zmod) && right == 0.0) {
        warningfmt("division-by-zero","Division by zero, result set to be zero");
        return 0;
    }
    if (oper == zdiv && right != 0.0) {
        if ( !kind_is_decimal(left_kind) && !kind_is_decimal(right_kind))
            return (zdouble)(int64_t)signed_div_mod(0, (int64_t)left, (int64_t)right);
        return (left / right);
    } else if (oper == zmod)
        return (zdouble)(int64_t)signed_div_mod(1, (int)left, (int)right);
    else if (oper == zle)
        return (left <= right);
    else if (oper == zge)
        return (left >= right);
    else if (oper == zlt)
        return (left < right);
    else if (oper == zgt)
        return (left > right);
    else if (oper == asr) {
        int width = left_kind == KIND_LONGLONG ? 64 : left_kind == KIND_LONG ? 32 : 16;
        /* A negative count is undefined. Saturate it like a count at
           or above the width, and do not shift by it on the host. */
        if (right < 0 || right >= width) {
            warningfmt("limited-range", "Right shifting by more than size of object, changed to zero");
            return left < 0 ? -1 : 0;
        }
        if ( is16bit ) return ((int16_t)(int64_t)left) >> (int16_t)right;
        else if (left_kind == KIND_LONG) return ((int32_t)(int64_t)left) >> (int)right;
        else return (int64_t)((int64_t)left) >> (int)right;
    } else
        return (CalcStand(left_kind, left, oper, right));
}

zdouble calcun(
    Kind   left_kind,
    zdouble left,
    void (*oper)(LVALUE *),
    Kind   right_kind,
    zdouble right)
{
    if ( !kind_is_decimal(left_kind) && !kind_is_decimal(right_kind)) {
        left = truncl(left);
        right = truncl(right);
    }
    /* C90 has no % for a floating operand. The runtime path rejects it too. */
    if (oper == zmod && (kind_is_decimal(left_kind) || kind_is_decimal(right_kind))) {
        errorfmt("Cannot apply operator %% to floating point", 1);
        return 0;
    }
    if ((oper == zdiv || oper == zmod) && right == 0.0) {
        warningfmt("division-by-zero","Division by zero, result set to be zero");
        return 0;
    }

    if (oper == zdiv)   {
        if ( !kind_is_decimal(left_kind) && !kind_is_decimal(right_kind)) {
            return ((uint64_t)left / (uint64_t)right);
        }
        return (left / right);
    } else if (oper == zmod)
        return ((uint64_t)left % (uint64_t)right);
    else if (oper == zle)
        return (left <= right);
    else if (oper == zge)
        return (left >= right);
    else if (oper == zlt)
        return (left < right);
    else if (oper == zgt)
        return (left > right);
    else if (oper == asr) {
        int width = left_kind == KIND_LONGLONG ? 64 : left_kind == KIND_LONG ? 32 : 16;
        /* A negative count is undefined. Saturate it like a count at
           or above the width, and do not shift by it on the host. */
        if (right < 0 || right >= width) {
            warningfmt("limited-range", "Right shifting by more than size of object, changed to zero");
            return 0;
        }
        return ((uint64_t)left >> (int)right);
    } else
        return (CalcStand(left_kind, left, oper, right));
}

/*
 * Calculations..standard ones - same for U & S 
 */

zdouble CalcStand(
    Kind left_kind,
    zdouble left,
    void (*oper)(LVALUE *),
    zdouble right)
{
    if (oper == zor)
        return ((uint64_t)left | (uint64_t)right);
    else if (oper == zxor)
        return ((uint64_t)left ^ (uint64_t)right);
    else if (oper == zand)
        return ((uint64_t)left & (uint64_t)right);
    else if (oper == mult)
        return (left * right);
    else if (oper == asl) {
        int width = left_kind == KIND_LONGLONG ? 64 : left_kind == KIND_LONG ? 32 : 16;
        /* A negative count is undefined. Saturate it like a count at
           or above the width, and do not shift by it on the host. */
        if (right < 0 || right >= width) {
            warningfmt("limited-range", "Left shifting by more than size of object, changed to zero");
            return 0;
        }
        return (zdouble)((uint64_t)left << (unsigned int)right);
    } else if (oper == zeq)
        return (left == right);
    else if (oper == zne)
        return (left != right);
    else
        return (0);
}

/* Complains if an operand isn't int */
int intcheck(LVALUE* lval, LVALUE* lval2)
{
    if ( kind_is_decimal(lval->val_type)|| kind_is_decimal(lval2->val_type) ) {
        errorfmt("Operands must be integer types", 0);
        return -1;
    }
    return 0;
}

/* A _Bool constant is 0 or 1. Integer bits follow the folded value.
 * valid, when supplied, is set: a static initialiser must record the bits.
 */
zdouble fold_bool_const(zdouble value, uint64_t *bits, int update_bits, int *valid)
{
    value = (value != 0);
    if (bits != NULL && update_bits)
        *bits = (value != 0);
    if (valid != NULL)
        *valid = 1;
    return value;
}

/* Forces result, having type t2, to have type t1.
   A _Bool destination becomes 0 or 1. A constant is folded by the caller. */
void force(Kind t1, Kind t2, char isunsigned1, char isunsigned2, int isconst, int dest_isbool)
{
    if (t2 == KIND_CARRY) {
        gen_conv_carry2int();
        isunsigned2 = NO;
        t2 = KIND_INT;
    }

    if (dest_isbool && !isconst) {
        if (kind_is_floating(t2) || t2 == KIND_FLOAT)
            gen_conv_to_bool_decimal(t2 == KIND_FLOAT16 ? KIND_FLOAT16 : KIND_DOUBLE);
        else if (t2 == KIND_LONGLONG)
            gen_conv_to_bool_llong();
        else if (t2 == KIND_LONG || t2 == KIND_ACCUM32)
            gen_conv_to_bool_long();
        else if (t2 == KIND_CPTR)
            gen_conv_to_bool_cptr();
        else
            gen_conv_to_bool_int();
        return;
    }

    if (kind_is_decimal(t1)) {
        zconvert_to_decimal(t2, t1, isunsigned2);
    } else {
        if (kind_is_decimal(t2)) {
            zconvert_from_decimal(t2, t1, isunsigned1);
            return;
        }
    }

    if (t1 == KIND_LONGLONG) {
        if (t2 != KIND_LONGLONG ) {
            zconvert_to_llong(t2, isunsigned2);
        }
        return;
    }

    /* t2 =source, t1=dest */
    /* int to long, if signed, do sign, if not ld de,0 */
    /* Check to see if constant or not... */
    if (t1 == KIND_LONG) {
        if (t2 != KIND_LONG ) {
            zconvert_to_long(t2, isunsigned2);
        }
        return;
    }

    if ( t2 == KIND_LONGLONG ) {
        if ( t1 != KIND_LONGLONG && !kind_is_decimal(t1)) {
            /* Low 32 bits land in DEHL. A char destination masks the low byte. */
            zconvert_to_long(t2, isunsigned2);
            if (t1 == KIND_CHAR && !isconst) {
                if (isunsigned1 == NO)
                    gen_conv_sint2char();
                else
                    gen_conv_uint2char();
            }
        }
        return;
    }
    

    /* Converting between pointer types..far and near */
    if (t1 == KIND_CPTR && t2 != KIND_CPTR && t2 != KIND_LONG && !kind_is_decimal(t2))
        gen_conv_uint2long();           /* bank 0 */
    else if (t2 == KIND_CPTR && (t1 == KIND_INT || t1 == KIND_PTR))
        warningfmt("incompatible-pointer-types","Narrowing pointer from far to near");
        
    /* Char conversion. The source signedness does not change the call. */
    if (t1 == KIND_CHAR && !isconst) {
        if (isunsigned1 == NO)
            gen_conv_sint2char();
        else
            gen_conv_uint2char();
    }
}

/*
 * If only one operand is KIND_DOUBLE, converts the other one to
 * KIND_DOUBLE.  Returns 1 if result will be KIND_DOUBLE
 *
 * Maybe should an operand in here for KIND_LONG?
 */
int widen_if_float(LVALUE* lval, LVALUE* lval2, int operator_is_commutative)
{
    if (kind_is_floating(lval2->val_type)) {
        if ( kind_is_floating(lval->val_type)) {
            // Both are floating but different types
            if ( lval->val_type == KIND_DOUBLE) {
                // RHS is _Float16 or fixed, LHS is double, promote RHS
                zconvert_to_decimal(lval2->val_type, lval->val_type, lval2->ltype->isunsigned);
                lval2->val_type = lval->val_type;
                lval2->ltype = lval->ltype;
                return 1;
            }
            // RHS is double, LHS is _Float16, promote LHS
            // Fall thrrough
        }
        if (lval->val_type != lval2->val_type ) {
            zconvert_stacked_to_decimal(lval->val_type, lval2->val_type, lval->ltype->isunsigned, operator_is_commutative);
            lval->val_type = lval2->val_type; /* type of result */
            lval->ltype = lval2->ltype;
        }
        return 1;
    } else if (kind_is_floating(lval->val_type)) {
        zconvert_to_decimal(lval2->val_type, lval->val_type, lval2->ltype->isunsigned);
        lval2->val_type = lval->val_type;
        lval2->ltype = lval->ltype;
        return 1;
    } else if ( kind_is_fixed(lval2->val_type) ) {
        if (lval->val_type != lval2->val_type ) {
            zconvert_stacked_to_decimal(lval->val_type, lval2->val_type, lval->ltype->isunsigned, operator_is_commutative);
            lval->val_type = lval2->val_type; /* type of result */
            lval->ltype = lval2->ltype;
        }
        return 1;
    } else if ( kind_is_fixed(lval->val_type) ) {
        zconvert_to_decimal(lval2->val_type, lval->val_type, lval2->ltype->isunsigned);
        lval2->val_type = lval->val_type;
        lval2->ltype = lval->ltype;
        return 1;
    }
    return 0;
}

static int plain_integer(const LVALUE *v)
{
    if (!v || !v->ltype || v->ptr_type)
        return 0;
    if (v->val_type == KIND_CPTR || v->val_type == KIND_PTR)
        return 0;
    if (ispointer(v->ltype) || v->ltype->kind == KIND_ARRAY)
        return 0;
    return kind_is_integer(v->ltype->kind) || kind_is_integer(v->val_type);
}

void widenintegers(LVALUE* lval, LVALUE* lval2)
{
    if (lval2->val_type == KIND_CARRY) {
        gen_conv_carry2int();
        lval2->ltype = type_int;
        lval2->val_type = KIND_INT;
    }

    if (lval2->val_type == KIND_LONGLONG) {
        /* Second operator is long long */
        if (lval->val_type != KIND_LONGLONG)
            zwiden_stack_to_llong(lval);
        if (plain_integer(lval) && plain_integer(lval2))
            set_common_integer(lval, lval->ltype, lval2->ltype);
        else if (lval->val_type != KIND_LONGLONG) {
            if ( lval->ltype->isunsigned || lval2->ltype->isunsigned )
                lval->ltype = type_ulonglong;
            else
                lval->ltype = type_longlong;
            lval->val_type = KIND_LONGLONG;
        }
        return;
    }

    if (lval->val_type == KIND_LONGLONG) {
        if (lval2->val_type != KIND_LONGLONG )
            zconvert_to_llong(lval2->val_type, lval2->ltype->isunsigned);
        if (plain_integer(lval) && plain_integer(lval2))
            set_common_integer(lval, lval->ltype, lval2->ltype);
        else if (lval->ltype->kind != KIND_LONGLONG) {
            if ( lval->ltype->isunsigned || lval2->ltype->isunsigned)
                lval->ltype = type_ulonglong;
            else
                lval->ltype = type_longlong;
            lval->val_type = KIND_LONGLONG;
        }
        return;
    }

    if (lval2->val_type == KIND_LONG || lval2->val_type == KIND_CPTR) {
        /* Second operator is long */
        if (lval->val_type != KIND_LONG && lval->val_type != KIND_CPTR) {
            zwiden_stack_to_long(lval);
            lval->val_type = KIND_LONG;
        }
        if (lval2->val_type == KIND_CPTR) {
        } else if (plain_integer(lval) && plain_integer(lval2)) {
            set_common_integer(lval, lval->ltype, lval2->ltype);
        } else if (lval->ptr_type != KIND_NONE) {
            /* Pointer or array plus a long index: the addition is 32-bit,
               but the result stays a pointer so a following * can
               dereference it. */
        } else if ( lval->ltype->isunsigned || lval2->ltype->isunsigned) {
            lval->ltype = type_ulong;
        } else {
            lval->ltype = type_long;
        }
        return;
    }

    if (lval->val_type == KIND_LONG || lval->val_type == KIND_CPTR ) {
        if (lval2->val_type != KIND_LONG && lval2->val_type != KIND_CPTR)
            zconvert_to_long(lval2->val_type, lval2->ltype->isunsigned);
        if (lval->val_type == KIND_LONG && plain_integer(lval) && plain_integer(lval2))
            set_common_integer(lval, lval->ltype, lval2->ltype);
        else if ( lval->val_type == KIND_LONG ) {
            if ( lval->ltype->isunsigned || lval2->ltype->isunsigned)
                lval->ltype = type_ulong;
            else
                lval->ltype = type_long;
        }
        return;
    }

    /* Char promotes to signed int. unsigned char + signed int stays signed. */
    if (plain_integer(lval) && plain_integer(lval2)) {
        set_common_integer(lval, lval->ltype, lval2->ltype);
        return;
    }

    if ( lval->val_type == KIND_CHAR && lval2->val_type == KIND_INT ) {
        if ( lval->ltype->isunsigned || lval2->ltype->isunsigned ) {
            lval->ltype = type_uint;
        } else {
            lval->ltype = type_int;
        }
        lval->val_type = KIND_INT;
    }

    if ( lval->ltype->isunsigned != lval2->ltype->isunsigned ) {
        if ( lval->ltype->kind == KIND_CHAR ) {
            lval->ltype = type_uchar;
        } else if ( lval->ltype->kind == KIND_INT ) {
            lval->ltype = type_uint;
        }
    }
}

/*
 * true if val1 -> int pointer or int array and
 * val2 not ptr or array
 */
int dbltest(LVALUE* lval, LVALUE* lval2)
{
    if (lval->ptr_type) {
        if (lval->ptr_type == KIND_CHAR)
            return (0);
        if (lval2->ptr_type)
            return (0);
        return (1);
    } else
        return (0);
}

/*
 * determine type of binary operation
 */
void result(LVALUE* lval, LVALUE* lval2)
{
    if (lval->ptr_type && lval2->ptr_type) {
        lval->ptr_type = KIND_NONE; /* ptr-ptr => int */
        lval->wide_lit = 0;
        lval->wide_conv = 0;
        lval->wide_elem = 0;
        if (lval->val_type == KIND_CPTR) {
            lval->val_type = KIND_LONG;
            lval->ltype = type_long;
        } else {
            lval->val_type = KIND_INT;
            lval->ltype = type_int;            
        }
        lval->indirect_kind = KIND_NONE;
    } else if (lval2->ptr_type) { /* ptr +- int => ptr */
        lval->symbol = lval2->symbol;
        lval->ltype = lval2->ltype;
        lval->indirect_kind = lval2->indirect_kind;
        lval->ptr_type = lval2->ptr_type;
        lval->wide_lit = lval2->wide_lit;
        lval->wide_conv = lval2->wide_conv;
        lval->wide_elem = lval2->wide_elem;
    }
}

/* addstk returns 0 when the operand type was not stored. */
static void save_stacked_pointer(LVALUE *lval)
{
    if (addstk(lval) == 0)
        errorfmt("Expression has too many stacked operands", 1);
    gen_save_pointer(lval);
}

/*
 * prestep - preincrement or predecrement lvalue
 */

void prestep(
    LVALUE* lval,
    int n,
    void (*step)(LVALUE *lval))
{
    if (heira(lval) == 0) {
        needlval();
    } else {
        int saved = 0;  // Have we saved a pointer on the stack

        /* The store below is a side effect of this expression's value. */
        lval->has_side_effect = 1;
        if (lval->indirect_kind) {
            saved = 1;
            save_stacked_pointer(lval);
        }
        rvalue(lval);  // Load the parameter
        //intcheck(lval, lval);
        switch (lval->ptr_type) {
        case KIND_LONGLONG:
            zadd_const(lval, n * 8);
            break;
        case KIND_DOUBLE:
            zadd_const(lval, n * c_fp_size);
            break;
        case KIND_STRUCT:
            zadd_const(lval, n * lval->ltype->ptr->tag->size);
            break;
        case KIND_ARRAY:
            if (lval->ltype && lval->ltype->ptr && lval->ltype->ptr->size > 0)
                zadd_const(lval, n * lval->ltype->ptr->size);
            else
                (*step)(lval);
            break;
        case KIND_LONG:
        case KIND_ACCUM32:
            zadd_const(lval, n * 4);
            break;
        case KIND_CPTR:
            zadd_const(lval, n * 3);
            break;
        case KIND_INT:
        case KIND_FLOAT16:
        case KIND_PTR:
        case KIND_ACCUM16:
            zadd_const(lval, n * 2);
            break;
        default:
            (*step)(lval);
            break;
        }
        /* Far pointer arithmetic is a 32-bit add. Carry out of the 24
           value bits lands in D, and D is padding. The store writes the
           three address bytes; this result is still in the registers. */
        if (lval->val_type == KIND_CPTR)
            ol("ld\td,0");
        /* A _Bool is 0 or 1. Bit-fields normalise inside putstk. */
        if (lval->ltype->isbool && lval->ltype->bit_size == 0)
            gen_conv_to_bool_int();
        if ( saved == 0 ) {
            // We've not saved a pointer on stack, eg for a global variable
            Kind save = lval->indirect_kind;
            lval->indirect_kind = KIND_NONE;
            store(lval);
            lval->indirect_kind = save;
        } else {
            store(lval);
        }
    }
}

/* Pop into a register and keep the compiler's stack depth in step. */
static void popreg(const char *reg)
{
    outfmt("\tpop\t%s\n", reg);
    Zsp += 2;
}

static void pushreg(const char *reg)
{
    outfmt("\tpush\t%s\n", reg);
    Zsp -= 2;
}

/*
 * Postfix _Bool. The result is the old 0/1. The stored byte is the
 * stepped value normalised back to 0 or 1. The old value is parked
 * under the address so putstk still pops the destination.
 * Stack on entry to the far shuffle: [far_hi, far_lo, old], HL = new.
 * On exit: [old, far_hi, far_lo], HL unchanged.
 */
static void bury_old_under_far(void)
{
    popreg("bc");            /* old */
    popreg("de");            /* far_lo */
    ol("ex\t(sp),hl");       /* HL = far_hi, stack = [new] */
    pushreg("bc");           /* stack = [new, old] */
    ol("ex\t(sp),hl");       /* HL = old, stack = [new, far_hi] */
    popreg("bc");            /* far_hi; DE still far_lo */
    ol("ex\t(sp),hl");       /* HL = new, stack = [old] */
    pushreg("bc");
    pushreg("de");           /* [old, far_hi, far_lo] */
}

static void poststep_bool(LVALUE *lval, void (*step)(LVALUE *lval))
{
    if (lval->indirect_kind) {
        save_stacked_pointer(lval);
    }
    rvalue(lval);
    zpush();
    (*step)(lval);
    gen_conv_to_bool_int();
    if (lval->indirect_kind == KIND_NONE) {
        store(lval);
        popreg("hl");
        return;
    }
    if (lval->flags & FARACC)
        bury_old_under_far();
    else {
        popreg("de");        /* old */
        popreg("bc");        /* address */
        pushreg("de");
        pushreg("bc");       /* [old, address] */
    }
    store(lval);
    popreg("hl");
}

/*
 * poststep - postincrement or postdecrement lvalue
 */
void poststep(
    int k,
    LVALUE* lval,
    int n,
    void (*step)(LVALUE *lval),
    void (*unstep)(LVALUE *lval))
{
    if (k == 0) {
        needlval();
    } else if (lval->ltype && lval->ltype->isbool) {
        poststep_bool(lval, step);
        lval->has_side_effect = 1;
    } else {
        /* The store below is a side effect of this expression's value. */
        lval->has_side_effect = 1;
        if (lval->indirect_kind) {
            save_stacked_pointer(lval);
        }
        rvalue(lval);
        switch (lval->ptr_type) {
        case KIND_DOUBLE:
            nstep(lval, n * c_fp_size, unstep);
            break;
        case KIND_LONGLONG:
            nstep(lval, n * 8, unstep);
            break;
        case KIND_STRUCT:
            nstep(lval, n * lval->ltype->ptr->tag->size, unstep);
            break;
        case KIND_ARRAY:
            if (lval->ltype && lval->ltype->ptr && lval->ltype->ptr->size > 0)
                nstep(lval, n * lval->ltype->ptr->size, unstep);
            else {
                (*step)(lval);
                store(lval);
                if (unstep)
                    (*unstep)(lval);
            }
            break;
        case KIND_LONG:
        case KIND_ACCUM32:
            nstep(lval, n * 4, unstep);
            break;
        case KIND_CPTR:
            nstep(lval, n * 3, unstep);
            break;
        case KIND_INT:
        case KIND_FLOAT16:
        case KIND_PTR:
        case KIND_ACCUM16:
            (*step)(lval);
        default:
            (*step)(lval);
            store(lval);
            if (lval->ltype->bit_size) {
                int unused = at_field_value_end();

                (*unstep)(lval);
                gen_field_value(lval);
                if (unused)
                    end_field_value();
                break;
            }
            if (unstep)
                (*unstep)(lval);
            if (lval->ptr_type == KIND_INT||lval->ptr_type ==KIND_PTR||lval->ptr_type==KIND_FLOAT16)
                if (unstep)
                    (*unstep)(lval);
            break;
        }
    }
}

/*
 * generate code to postincrement by n
 * no need to change for long pointers since we're going to have
 * memory pools..
 */
void nstep(
    LVALUE* lval,
    int n,
    void (*unstep)(LVALUE *lval))
{
    zadd_const(lval, n);
    store(lval);
    if (unstep)
        zadd_const(lval, -n);
}

/* The qualifier lives on the type. copy_const mirrors it onto the symbol.
   Initialisers do not call store, so a store here is an assignment.
   deref() clears the symbol, so *p and a[i] are seen on ltype only.
   A member of a const aggregate is invisible to this check: member
   lookup replaces the aggregate type. qualify_member copies that const
   onto the member type first. Without the copy, constmem.c reports 1
   of 10 stores, the whole aggregate only. */
static void diagnose_const_modify(LVALUE *lval)
{
    if ( (lval->ltype == NULL || lval->ltype->isconst == 0) &&
         (lval->symbol == NULL || lval->symbol->isconst == 0) )
        return;
    if ( lval->symbol && lval->symbol->name[0] )
        errorfmt("Attempt to modify const lvalue \'%s\'", 0, lval->symbol->name);
    else
        errorfmt("Attempt to modify const lvalue", 0);
}

void store(LVALUE* lval)
{
    diagnose_const_modify(lval);
    if ( lval->symbol )
        lval->symbol->isassigned = YES;
    if (lval->symbol && (lval->symbol->type == KIND_PORT8 || lval->symbol->type == KIND_PORT16) ) {
        gen_intrinsic_out(lval->symbol);
    } else if (lval->indirect_kind == KIND_NONE)
        gen_store_static(lval->symbol);
    else
        putstk(lval);
}

/*
 * push address only if it's not that of a two byte quantity at TOS
 * or second TOS.  In either of those cases, forget address calculation
 * This should be followed by a smartstore()
 */
void smartpush(LVALUE* lval, char* before)
{
   // outfmt(";%s Indirect kind %d kind %d flags %d\n",lval->ltype->name,lval->ltype->kind, lval->indirect_kind,lval->flags);
    if ( lval->ltype->size != 2 || lval->symbol == NULL || lval->symbol->storage != STKLOC || lval->ltype->kind == KIND_STRUCT )  {
        save_stacked_pointer(lval);
    } else {
        switch ((lval->symbol->offset.i) - Zsp) {
        case 0:
        case 2:
            if (before)
                clearstage(before, 0);
            break;
        default:
            save_stacked_pointer(lval);
        }
    }
}

/*
 * store thing in primary register at address taking account
 * of previous preparation to store at TOS or second TOS
 */
void smartstore(LVALUE* lval)
{
    if (lval->ltype->size != 2 || lval->symbol == NULL || lval->symbol->storage != STKLOC || lval->ltype->kind == KIND_STRUCT ) {
        store(lval);
    } else {
        switch ((lval->symbol->offset.i) - Zsp) {
        case 0:
            diagnose_const_modify(lval);
            lval->symbol->isassigned = YES;
            puttos();
            break;
        case 2:
            diagnose_const_modify(lval);
            lval->symbol->isassigned = YES;
            put2tos();
            break;
        default:
            store(lval);
        }
    }
}


void rvalue(LVALUE* lval)
{
    int isvolatile = lval->ltype && lval->ltype->isvolatile;
    int saved_volatile_output;

    /* Reading a volatile lvalue is an observable side effect. Mark the
       load so a consumer that can truncate staged code keeps it, and
       keep copt from folding the emitted read away. */
    if (isvolatile)
        lval->has_side_effect = 1;
    if ( lval->symbol && lval->symbol->isassigned == NO && buffer_fps_num == 0 ) {
        warningfmt("maybe-uninitialized","Variable '%s' may be used before initialisation", lval->symbol->name);
    }
    saved_volatile_output = volatile_output;
    if (isvolatile)
        volatile_output = saved_volatile_output + 1;
    if (lval->symbol && (lval->symbol->type == KIND_PORT8  || lval->symbol->type == KIND_PORT16) ) {
        gen_intrinsic_in(lval->symbol);
    } else if (lval->symbol && lval->indirect_kind == KIND_NONE) {
        gen_load_static(lval->symbol);
    } else {           
        gen_load_indirect(lval);
    }
    volatile_output = saved_volatile_output;
    if (lval->cast_type ) docast(lval, lval);
}

/* Width of a stored integer type. 0 means the type has no usable width. */
static int operand_bits(const Type *type)
{
    if (!type || type->size <= 0 || type->size > 8)
        return 0;
    return type->size * 8;
}

static uint64_t low_mask(int bits)
{
    if (bits >= 64)
        return UINT64_MAX;
    if (bits <= 0)
        return 0;
    return (UINT64_C(1) << bits) - 1;
}

/* Constant bits in its own type. Prefer the exact integer; zdouble is only
   a fallback, and it is exact for every value this fold sees up to 2^53. */
static uint64_t constant_bits(const LVALUE *value)
{
    int bits = operand_bits(value->ltype);
    uint64_t raw;

    if (bits <= 0)
        bits = 64;
    if (value->int_const_valid)
        raw = value->int_const_val;
    else
        raw = (uint64_t)(int64_t)value->const_val;
    return raw & low_mask(bits);
}

static int64_t constant_signed(const LVALUE *value)
{
    int bits = operand_bits(value->ltype);
    uint64_t low = constant_bits(value);

    if (bits <= 0 || bits >= 64)
        return (int64_t)low;
    if (value->ltype && value->ltype->isunsigned)
        return (int64_t)low;
    if (low & (UINT64_C(1) << (bits - 1)))
        return (int64_t)(low | ~low_mask(bits));
    return (int64_t)low;
}

/* Value of the constant after conversion to an unsigned type of `width` bits. */
static uint64_t constant_mod_unsigned(const LVALUE *value, int width)
{
    if (value->ltype && value->ltype->isunsigned)
        return constant_bits(value) & low_mask(width);
    return (uint64_t)constant_signed(value) & low_mask(width);
}

static int compare_outside(void (*oper)(LVALUE *), int above)
{
    if (above) {
        if (oper == zlt || oper == zle || oper == zne)
            return 1;
        if (oper == zgt || oper == zge || oper == zeq)
            return 0;
    } else {
        if (oper == zgt || oper == zge || oper == zne)
            return 1;
        if (oper == zlt || oper == zle || oper == zeq)
            return 0;
    }
    return -1;
}

/* Fold lhs OP constant when every value of lhs, after the usual arithmetic
   conversions, compares the same way. The constant is converted into that
   common type first: (int)INT_MIN against an unsigned int of the same rank
   is 32768u, inside the unsigned range, and must not fold. A signed value
   converted to a wider unsigned type occupies two intervals, so a constant
   in the gap is not folded. Equality at either end of one interval stays
   unfolded. Same rule as 80cc range_elide_compare. */
int check_range(LVALUE *lval, const Type *lhs)
{
    int cw, cu;
    int lb;
    void (*oper)(LVALUE *) = lval->binop;

    if (!lhs || !lval->ltype || !kind_is_integer(lhs->kind)
        || !kind_is_integer(lval->ltype->kind))
        return -1;
    lb = operand_bits(lhs);
    if (lb <= 0)
        return -1;
    common_integer(lhs, lval->ltype, &cw, &cu);
    if (cw <= 0)
        return -1;

    /* Sign-extended negatives and the non-negative values are not one
       interval. `<` is not the same answer for both. */
    if (cu && !lhs->isunsigned && lb < cw)
        return -1;

    if (cu) {
        uint64_t hi = lhs->isunsigned ? (low_mask(lb) & low_mask(cw))
                                      : low_mask(cw);
        uint64_t cmod = constant_mod_unsigned(lval, cw);

        if (cmod > hi)
            return compare_outside(oper, 1);
        return -1;
    }

    {
        int64_t lo, hi, cs;

        if (lhs->isunsigned) {
            /* An unsigned 64-bit value does not fit in a signed common type
               on this target; usual arithmetic conversions keep it unsigned. */
            if (lb >= 63)
                return -1;
            lo = 0;
            hi = (int64_t)low_mask(lb);
        } else if (lb >= 64) {
            lo = INT64_MIN;
            hi = INT64_MAX;
        } else {
            lo = -(int64_t)(UINT64_C(1) << (lb - 1));
            hi = (int64_t)((UINT64_C(1) << (lb - 1)) - 1);
        }
        cs = constant_signed(lval);
        if (cs > hi)
            return compare_outside(oper, 1);
        if (cs < lo)
            return compare_outside(oper, 0);
    }
    return -1;
}

#define CHECK(v, min, max) do { \
        if ( v < min || v > max ) warningfmt("limited-range","Value is out of range for assignment"); \
    } while (0)

void check_assign_range(Type *type, double const_value)
{
    Kind lhs_val_type = type->kind;

    /* Conversion to _Bool is defined for every value. */
    if (type->isbool)
        return;
    int  factor = type->bit_size ? ((1 << type->bit_size) - 1) : 0xffff;
    /* Width of the signed minimum. A full int is 16 bits, a full char 8.
       -(32767 & factor) is one short of the two's-complement minimum. */
    int  bits = type->bit_size ? type->bit_size : (lhs_val_type == KIND_CHAR ? 8 : 16);
    int  smin = -(int)(1u << (bits - 1));

    if ( lhs_val_type == KIND_INT && !isutype(type) ) {
        CHECK(const_value, smin, (65535 & factor));
    } else if ( lhs_val_type == KIND_INT && isutype(type) ) {
        CHECK(const_value, 0, (65535 & factor));
    } else if ( lhs_val_type == KIND_CHAR && !isutype(type) ) {
        CHECK(const_value, smin, (255 & factor));
    } else if ( lhs_val_type == KIND_CHAR && isutype(type) ) {
        CHECK(const_value, 0, (255 & factor));
    }
}
#undef CHECK

/** 
 * \retval 1 - If constant true
 * \retval 0 - If constant false
 * \retval -1 - Not constant
 */
int test(int label, int parens)
{
    char *before, *start;
    LVALUE lval={0};
    
    if (parens)
        needchar('(');
    while (1) {
        setstage(&before, &start);
        if (heir1(&lval)) {
            rvalue(&lval);
        }
        if (cmatch(','))
            clearstage(before, start);
        else
            break;
    }
    if (parens)
        needchar(')');
    if (lval.is_const) { /* constant expression */
        clearstage(before, 0);
        lval.binop = NULL;
        /* 1 = constant true, 0 = constant false. The value itself is not a
           tri-state: 2 and 0.5 must not fall through as "not handled". */
        return lval.const_val != 0;
    }
    
    if (lval.binop == dummy || check_lastop_was_testjump(&lval)) {
        if (lval.binop == dummy) {
            lval.val_type = KIND_INT; /* logical always int */
            lval.ltype = type_int;
        }
        testjump(&lval, label);
    } else {
        jumpnc(label);
    }
    clearstage(before, start);
    return -1;
}

/*
 * evaluate constant expression
 * return TRUE if it is a constant expression
 */
int constexpr_exact(double *val, uint64_t *ival, int *ival_valid,
                    Kind *type, int flag, int *isunsigned)
{
    char *before, *start;
    zdouble valtemp;
    int con;
    int savesp = Zsp;
    int valtype;
    Type   *type_ptr;
    
    setstage(&before, &start);
    valtype = expression_exact(&con, &valtemp, ival, ival_valid, &type_ptr);
    *val = valtemp;
    clearstage(before, 0); /* scratch generated code */
    *type = valtype;
    if (isunsigned)
        *isunsigned = type_ptr && type_ptr->isunsigned;
    Zsp = savesp;
    if (flag && con == 0)
        errorfmt("Expecting constant expression", 0 );
    return con;
}

int constexpr(double *val, Kind *type, int flag)
{
    return constexpr_exact(val, NULL, NULL, type, flag, NULL);
}

/* Pointer scaling wraps. A signed host multiply of a large index is
   undefined; the low 32 bits are the offset stored in an int. */
static int scale_wrapped(int val, int step)
{
    return (int)(uint32_t)((uint64_t)(uint32_t)val * (uint64_t)(uint32_t)step);
}

/*
 * scale constant value according to type
 */
void cscale(Type *type, int* val)
{
    /* A pointer to an array steps by the whole array. size/len is the
       element size, so a complete array uses size here. An incomplete
       array keeps the size/len formula below. */
    if (ispointer(type) && type->ptr && type->ptr->kind == KIND_ARRAY
        && type->ptr->size > 0) {
        *val = scale_wrapped(*val, type->ptr->size);
        return;
    }
    if ( type->size == -1 || ispointer(type)) { 
        // It's an array of unknown length
        *val = scale_wrapped(*val, type->ptr->size / type->ptr->len);
        return;
    }
    *val = scale_wrapped(*val, type->size / type->len);
}


/* Truncate a decimal constant toward zero. 2^63 is the first magnitude
   that does not fit in int64_t. long double holds it exactly, and a host
   double rounds INT64_MAX up to it, so the compare stays defined. */
static int64_t trunc_decimal_to_int64(zdouble value)
{
    const zdouble lim = 9223372036854775808.0L;

    if (value >= lim)
        return INT64_MAX;
    if (value < -lim)
        return INT64_MIN;
    return (int64_t)value;
}

/* Store the constant as the value of its current integer type.
   Unsigned keeps the low bits. Signed wraps two's complement and
   is sign-extended, so a later widen still sign-extends. */
void NormaliseIntegerConstant(LVALUE *lval)
{
    unsigned bits;
    uint64_t value;
    uint64_t mask;

    if (!lval || !lval->int_const_valid || !lval->ltype)
        return;
    if (!kind_is_integer(lval->ltype->kind))
        return;
    bits = lval->ltype->size > 0 ? (unsigned)lval->ltype->size * 8 : 64;
    if (bits >= 64) {
        lval->const_val = lval->ltype->isunsigned
            ? (zdouble)lval->int_const_val
            : (zdouble)(int64_t)lval->int_const_val;
        return;
    }
    mask = (UINT64_C(1) << bits) - 1;
    value = lval->int_const_val & mask;
    if (!lval->ltype->isunsigned && (value & (UINT64_C(1) << (bits - 1))))
        value |= UINT64_MAX << bits;
    lval->int_const_val = value;
    lval->const_val = lval->ltype->isunsigned
        ? (zdouble)(value & mask)
        : (zdouble)(int64_t)value;
}

/**
 * \param lval - The lval that holds the cast informatino
 * \param dest_lval - The lvalue that will be changed
 */
int docast(LVALUE* lval, LVALUE *dest_lval)
{
    Kind   t1 = lval->cast_type->kind, t2 = dest_lval->ltype->kind;

    /* A far pointer is 24 value bits in DEHL. D is padding, and a
       load clears it. The rewrite below treats the pointer as a long,
       so a constant is masked first and a value already in the
       registers loses that pad byte. A near pointer is rewritten to
       int and is not masked here. */
    if (t2 == KIND_CPTR) {
        if (dest_lval->is_const) {
            uint32_t bits = dest_lval->int_const_valid
                ? (uint32_t)dest_lval->int_const_val & 0xffffffu
                : (uint32_t)dest_lval->const_val & 0xffffffu;
            dest_lval->const_val = (zdouble)bits;
            if (dest_lval->int_const_valid)
                dest_lval->int_const_val = bits;
        } else {
            ol("ld\td,0");
        }
    }

    if ( t1 == KIND_ARRAY || t1 == KIND_PTR ) {
        t1 = KIND_INT;
    } else if ( t1 == KIND_CPTR ) {
        t1 = KIND_LONG;
    }
    if ( t2 == KIND_ARRAY || t2 == KIND_PTR ) {
        t2 = KIND_INT;
    } else if ( t2 == KIND_CPTR ) {
        t2 = KIND_LONG;
    }
    /* A _Bool constant is 0 or 1 before the integer record.
       An exact integer is normalised after the destination type
       is installed. A decimal constant has no integer bits:
       double, _Float16 and _Accum (a dotted literal, or an f16
       or k suffix on one) all leave int_const_valid clear.
       Truncate toward zero and record the bits, or (int)2.5 is
       a byte add and a constant pointer drops the offset.
       An integer token with an f or k suffix already has the bits.
       NormaliseIntegerConstant wraps this value to the destination. */
    if (lval->cast_type->isbool && dest_lval->is_const)
        dest_lval->const_val = fold_bool_const(dest_lval->const_val, &dest_lval->int_const_val,
                                               dest_lval->int_const_valid, NULL);
    if ( kind_is_integer(lval->cast_type->kind) && dest_lval->is_const
         && !dest_lval->int_const_valid) {
        int64_t val = trunc_decimal_to_int64(dest_lval->const_val);

        dest_lval->int_const_val = (uint64_t)val;
        dest_lval->int_const_valid = 1;
        dest_lval->const_val = (zdouble)val;
    }

    force(t1, t2, lval->cast_type->isunsigned, dest_lval->ltype->isunsigned, 0, lval->cast_type->isbool); // TODO lconst

    dest_lval->ltype = lval->cast_type;
    dest_lval->val_type = dest_lval->ltype->kind;
    if (!kind_is_floating(dest_lval->val_type))
        dest_lval->hex_valid = 0;
    if (dest_lval->int_const_valid && kind_is_integer(dest_lval->val_type))
        NormaliseIntegerConstant(dest_lval);
    lval->cast_type = NULL;
    dest_lval->ptr_type = KIND_NONE;
    if ( ispointer(dest_lval->ltype) ) {
        dest_lval->ptr_type = dest_lval->ltype->ptr->kind;
        /* djm long pointers */
        dest_lval->indirect_kind = dest_lval->val_type = dest_lval->ltype->kind;
    }
    return (1);
}

/*
 * Check whether a type is unsigned..
 */

int ulvalue(LVALUE* lval)
{
    return isutype(lval->ltype);
}


/*
 * Check to see whether an operation should be testjumped or not
 * i.e. can we trust the carry flag to be an accurate indicator
 * of the actual function
 *
 * Returns 1 if we should testjump i.e. ld a,h or l jp z, or 0 for carry conds
 *
 * Comparisons (l_ge, l_long_eq, …) finish in l_compare_result:
 * carry set and HL=1 for true, carry clear and HL=0 for false.
 * Jump on carry. Do not testjump H (it is 0) and do not or D/E
 * (those still hold the operands). KIND_CARRY is the same (set_carry).
 * dummy is handled at the call site (&&/|| sandwich is HL 0/1).
 */

int check_lastop_was_testjump(LVALUE* lval)
{
    void (*fn)(LVALUE *lval);

    if (lval->val_type == KIND_CARRY)
        return (0);
    fn = lval->binop;
    if (fn == zeq || fn == zne || fn == zge || fn == zle || fn == zgt || fn == zlt || fn == lneg || fn == dummy)
        return (0);
    return (1);
}

/*
 * Check whether previous operation was comparison (used for testjump!)
 * At the same time set the result to be of type KIND_INT
 */

int check_lastop_was_comparison(LVALUE* lval)
{
    void (*fn)(LVALUE *lval);
    fn = lval->binop;

    if (fn == zeq || fn == zne || fn == zge || fn == zle || fn == zgt || fn == zlt || fn == zle) {
        lval->val_type = KIND_INT;
        lval->ltype = type_int;
        return (0);
    }
    return (1);
}
