/*
 * cc4.c - fourth part of Small-C/Plus compiler
 *         routines for recursive descent
 *
 * $Id: expr.c,v 1.13 2016-03-29 13:39:44 dom Exp $
 *
 */


#include "ccdefs.h"

static int        heir1a(LVALUE *lval);
static int        heir2a(LVALUE *lval);
static int        heir2b(LVALUE *lval);
static int        heir234(LVALUE *lval, int (*heir)(LVALUE *lval), char opch, void (*oper)(LVALUE *lval), void (*constoper)(LVALUE *lval, int64_t value));
static int        heir2(LVALUE *lval);
static int        heir3(LVALUE *lval);
static int        heir4(LVALUE *lval);
static int        heir5(LVALUE *lval);
static int        heir6(LVALUE *lval);
static int        heir7(LVALUE *lval);
static int        heir8(LVALUE *lval);
static int        heir9(LVALUE *lval);
static int        heirb(LVALUE *lval);
static SYMBOL    *deref(LVALUE *lval, char isaddr);
static Type      *qualify_member(Type *type, int isconst, int isvolatile);
static int        member_parent_const(LVALUE *lval, Type *view);
static int        member_parent_volatile(Type *view);
static void       carry_arm_to_int(LVALUE *arm);


/* The value of an array in far memory is a far pointer to its first element */
static void decay_far_array(LVALUE *lval)
{
    if (lval->ltype && lval->ltype->kind == KIND_ARRAY && (lval->flags & FARACC)) {
        lval->ltype = make_pointer(lval->ltype->ptr);
        lval->ltype->kind = lval->val_type = KIND_CPTR;
        lval->ltype->size = 3;
        lval->ptr_type = lval->ltype->ptr->kind;
    }
}

/* Parse one expression into the value fields.
   `whole` is set for an argument or initialiser value: only then does
   the far-array decay, the __far struct diagnostic, the hex-constant
   note and the wide-pointer-cast flag belong to this parse.
   A subscript index (whole == 0) converts a comparison carry to int
   before scaling. It keeps three former omissions:
   - decay_far_array: an array-typed index is already invalid, and the
     subscript's far-base handling is on the base, not the index;
   - note_hex_constant: only the whole expression's value can be the
     hex float an argument, initialiser or return consumes; a nested
     index is an integer offset and must not publish that global note;
   - wide_ptr_cast_expr_set: only the final expression value feeds the
     initialiser wide-string check, not a nested index.
   `side_effects` receives lval.has_side_effect when non-NULL. */
static Kind expression_parse(int *con, zdouble *val, uint64_t *ival,
                             int *ival_valid, Type **type,
                             int *side_effects, int whole)
{
    LVALUE lval={0};

    if (heir1(&lval)) {
        rvalue(&lval);
    }
    if (whole)
        decay_far_array(&lval);
    else
        carry_arm_to_int(&lval);
    *con = lval.is_const;
    *val = lval.const_val;
    if (ival)
        *ival = lval.int_const_val;
    if (ival_valid)
        *ival_valid = lval.int_const_valid;
    *type = lval.ltype;
    if (side_effects)
        *side_effects = lval.has_side_effect;
    if (whole) {
        /* an argument or an initialiser: the copy reads near memory */
        if (lval.ltype && lval.ltype->kind == KIND_STRUCT && (lval.flags & FARACC))
            errorfmt("Cannot retrieve a struct via __far", 0);
        note_hex_constant(&lval);
        /* The initialiser check reads this value. A cast inside sizeof or
           on another operand is not the value. */
        wide_ptr_cast_expr_set(lval.wide_conv);
    }
    return lval.ltype ? lval.ltype->kind : KIND_NONE;
}

Kind expression_exact(int  *con, zdouble *val, uint64_t *ival,
                      int *ival_valid, Type **type)
{
    return expression_parse(con, val, ival, ival_valid, type, NULL, 1);
}

Kind expression(int *con, zdouble *val, Type **type)
{
    return expression_exact(con, val, NULL, NULL, type);
}

int heir1(LVALUE* lval)
{
    char *before, *start;
    LVALUE lval2={0}, lval3={0};
    void (*oper)(LVALUE *) = NULL;
    void  (*doper)(LVALUE *lval) = NULL;
    void (*constoper)(LVALUE *lval, int64_t constvalue) = NULL;
    int k;

    setstage(&before, &start);
    k = plnge1(heir1a, lval);
    if (lval->is_const) {
        load_constant(lval);
    }
    doper = NULL;
    if (cmatch('=')) {
        char *start1, *before1;
        if (k == 0) {
            if ( lval->ltype->kind != KIND_STRUCT ) {
                needlval();
                return 0;
            }
        }
        if (lval->indirect_kind)
            smartpush(lval, before);
        setstage(&before1, &start1);
        /* The stored sum is not the cast operand. An inner cast sets the
           flag again for its own operand. */
        {
            int saved_uchar = c_uchar_cast;

            c_uchar_cast = 0;
            if (heir1(&lval2))
                rvalue(&lval2);
            decay_far_array(&lval2);
            c_uchar_cast = saved_uchar;
        }

        /* If it's a const, then load it with the right type */
        if ( lval2.is_const ) {
            clearstage(before1, 0);
            lval2.val_type = lval->val_type;
            /* Keep the source type for the checks below. Bool folds in load_constant. */
            if (lval->ltype->isbool)
                lval2.ltype = lval->ltype;
            load_constant(&lval2);
        }

        if ( ispointer(lval->ltype)) {
            Type *rhs = lval2.ltype;

            if ( lval->ltype->ptr->kind == KIND_FUNC && rhs->kind == KIND_FUNC ) {
                rhs = make_pointer(rhs);
            }

            if (  rhs->kind == KIND_ARRAY ) {
                rhs = make_pointer(rhs->ptr);
            }

            if ( type_matches(lval->ltype, rhs) == 0 && lval->ltype->ptr->kind != KIND_VOID && 
                    ! (ispointer(rhs) && rhs->ptr->kind == KIND_VOID) )  {
                if ( ispointer(lval->ltype) && lval2.is_const && lval2.const_val == 0 ) {
                    // All good
                } else if ( type_matches_pointer(lval->ltype, lval2.ltype) == 0 ) {
                    UT_string *str;

                    utstring_new(str);
                    utstring_printf(str,"Assigning '%s', type: ", lval->ltype->name);
                    type_describe(lval->ltype,str);
                    utstring_printf(str," from ");
                    type_describe(rhs, str);
                    warningfmt("incompatible-pointer-types","%s", utstring_body(str));
                    utstring_free(str);
                }
            } else if ( lval->ltype->ptr->kind == KIND_FUNC && rhs->ptr->kind == KIND_FUNC ) {
                // Check flag assignment
                if ( (rhs->ptr->flags & FASTCALL) != (lval->ltype->ptr->flags & FASTCALL) ) {
                    if ( array_len(rhs->ptr->parameters) ) {
                        warningfmt("incompatible-function-types","Assigning %sFASTCALL function pointer with %sFASTCALL function", (lval->ltype->ptr->flags & FASTCALL) ? "" : "non-", (rhs->ptr->flags & FASTCALL) ? "" : "non-");
                    }
                }
                if ( (lval->ltype->ptr->flags & CALLEE) != (rhs->ptr->flags & CALLEE) ) {
                    warningfmt("incompatible-function-types","Assigning %sCALLEE function pointer with %sCALLEE function", (lval->ltype->ptr->flags & CALLEE) ? "" :  "non-",  (rhs->ptr->flags & CALLEE) ? "" : "non-");
                }
                if ( (lval->ltype->ptr->flags & SMALLC) != (rhs->ptr->flags & SMALLC) ) {
                    warningfmt("incompatible-function-types","Assigning %s function pointer with %s function", (lval->ltype->ptr->flags & SMALLC) ? "__smallc" : "__stdc", (rhs->ptr->flags & SMALLC) ? "__smallc" : "__stdc");
                }
            }
        } else if ( lval->ltype->kind == KIND_STRUCT ) {
            if ( lval2.ltype->kind != KIND_STRUCT ) {
                errorfmt("Cannot assign to aggregate",0);
            } else if ( lval2.flags & FARACC ) {
                errorfmt("Cannot retrieve a struct via __far", 0);
            }
        }
        if ( lval2.ltype->kind == KIND_VOID ) {
            warningfmt("void","Assigning from a void expression");
        }
        check_pointer_namespace(lval->ltype, lval2.ltype);

        if ( lval2.is_const) {
            check_assign_range(lval->ltype, lval2.const_val);
        }
        /* Widen with the source signedness. The destination flag zero-extends a negative source. */
        force(lval->val_type, lval2.val_type, lval->ltype->isunsigned, lval2.ltype->isunsigned, 0, lval->ltype->isbool);
        smartstore(lval);
        /* The stored value is also this expression's value, and the
           store itself is a side effect a consumer must not truncate. */
        lval->has_side_effect = 1;
        return 0;
    } else if (match("|=")) {
        oper = zor;
        constoper = zor_const;
    } else if (match("^=")) {
        oper = zxor;
        constoper = zxor_const;
    } else if (match("&=")) {
        oper = zand;
        constoper = zand_const;
    } else if (match("+="))
        oper = doper = zadd;
    else if (match("-="))
        oper = doper = zsub;
    else if (match("*=")) {
        oper = doper = mult;
        constoper = mult_const;
    } else if (match("/=")) {
        oper = doper = zdiv;
        constoper = zdiv_const;
    } else if (match("%=")) {
        oper = zmod;
        constoper = zmod_const;
    } else if (match(">>=")) {
        oper = asr;
        constoper = asr_const;
    } else if (match("<<=")) {
        oper = asl;
        constoper = asl_const;
    } else
        return k;

    /* if we get here we have an oper= */
    if (k == 0) {
        needlval();
        return 0;
    }
    lval3.symbol = lval->symbol;
    lval3.ltype = lval->ltype;
    lval3.indirect_kind = lval->indirect_kind;
    lval3.flags = lval->flags;
    lval3.val_type = lval->val_type;
    lval3.offset = lval->offset;
    lval3.base_offset = lval->base_offset;
    lval3.const_val = lval->const_val;
    lval3.is_const = lval->is_const;
    lval3.int_const_val = lval->int_const_val;
    lval3.int_const_valid = lval->int_const_valid;
    /* don't clear address calc we need it on rhs */
    if (lval->indirect_kind)
        smartpush(lval, 0);
    rvalue(lval);
    {
        int saved_uchar = c_uchar_cast;

        /* The right-hand side is not the cast operand. */
        c_uchar_cast = 0;
        if (oper == zadd || oper == zsub)
            plnge2b(heir1, lval, &lval2, oper);
        else
            plnge2a(heir1, lval, &lval2, oper, doper, constoper, NULL);
        c_uchar_cast = saved_uchar;
    }

    force(lval3.val_type, lval->val_type, lval3.ltype->isunsigned, lval->ltype->isunsigned, lval->is_const, lval3.ltype->isbool);
    smartstore(&lval3);
    /* The compound store is a side effect of this expression's value. */
    lval->has_side_effect = 1;
    return 0;
}

/* An integer value already lives in HL, or in DEHL / the i64 accumulator
   once it is long. KIND_CARRY is only the flag. */
static int arith_integer(const LVALUE *v)
{
    if (!v || !v->ltype || v->ptr_type)
        return 0;
    if (ispointer(v->ltype) || v->ltype->kind == KIND_ARRAY
        || v->ltype->kind == KIND_STRUCT || v->ltype->kind == KIND_FUNC)
        return 0;
    if (v->val_type == KIND_CPTR || v->val_type == KIND_PTR)
        return 0;
    if (kind_is_decimal(v->val_type) || kind_is_decimal(v->ltype->kind))
        return 0;
    if (v->val_type == KIND_CARRY)
        return 1;
    return kind_is_integer(v->ltype->kind) || kind_is_integer(v->val_type);
}

static int integer_reg_width(const LVALUE *v)
{
    if (v->val_type == KIND_LONGLONG)
        return 64;
    if (v->val_type == KIND_LONG)
        return 32;
    if (v->val_type == KIND_CARRY)
        return 0;
    return 16;
}

static void widen_primary_to(const LVALUE *v, int width)
{
    int uns = v->ltype && v->ltype->isunsigned;
    int w = integer_reg_width(v);

    if (v->val_type == KIND_CARRY) {
        gen_conv_carry2int();
        uns = 0;
        w = 16;
    }
    if (w >= width)
        return;
    if (width <= 32)
        zconvert_to_long(KIND_INT, uns);
    else if (w >= 32)
        zconvert_to_llong(KIND_LONG, uns);
    else
        zconvert_to_llong(KIND_INT, uns);
}

static void carry_arm_to_int(LVALUE *arm)
{
    if (arm->val_type != KIND_CARRY)
        return;
    gen_conv_carry2int();
    arm->val_type = KIND_INT;
    arm->ltype = type_int;
}

/* C90 6.3.15: both arithmetic arms use the usual arithmetic type.
   A constant condition still has that type. The kept value is widened
   when it is live; a folded constant is only retyped. */
static void retag_conditional(LVALUE *kept, const LVALUE *other)
{
    int width, uns;

    if (!arith_integer(kept) || !arith_integer(other))
        return;
    common_integer(kept->ltype, other->ltype, &width, &uns);
    if (!kept->is_const) {
        widen_primary_to(kept, width);
        kept->binop = NULL;
    }
    set_common_integer(kept, kept->ltype, other->ltype);
}

/* The true arm has already jumped to endlab. Widen whichever primary is
   live, then give the result the common type. Char values already occupy
   HL, so a char arm becomes an int without another extend. */
static void join_conditional(LVALUE *false_arm, const LVALUE *true_arm, int endlab)
{
    int width, uns, tw, fw, skiplab;

    common_integer(true_arm->ltype, false_arm->ltype, &width, &uns);
    tw = integer_reg_width(true_arm);
    fw = integer_reg_width(false_arm);
    if (fw < width && tw < width) {
        widen_primary_to(false_arm, width);
        gen_jp_label(skiplab = getlabel(), 0);
        postlabel(endlab);
        widen_primary_to(true_arm, width);
        postlabel(skiplab);
    } else if (tw < width) {
        gen_jp_label(skiplab = getlabel(), 0);
        postlabel(endlab);
        widen_primary_to(true_arm, width);
        postlabel(skiplab);
    } else {
        if (fw < width)
            widen_primary_to(false_arm, width);
        postlabel(endlab);
    }
    set_common_integer(false_arm, true_arm->ltype, false_arm->ltype);
}

/* A true comparison, !, or &&/|| yields integer 1. KIND_CARRY holds that
   only in the flag. copt rewrites the flag test and drops a 0/1 sandwich,
   so the true path must load 1 itself. Other values stay in HL, DEHL, or
   __i64_acc; testjump and jumpnc do not destroy those homes. */
static int omitted_true_is_one(const LVALUE *cond)
{
    void (*fn)(LVALUE *);

    if (cond->val_type == KIND_CARRY)
        return 1;
    fn = cond->binop;
    return fn == dummy || fn == lneg || fn == zeq || fn == zne
        || fn == zge || fn == zle || fn == zgt || fn == zlt;
}

static void materialise_omitted_true(LVALUE *cond)
{
    if (!omitted_true_is_one(cond))
        return;
    vconst(1);
    cond->val_type = KIND_INT;
    cond->ltype = type_int;
    cond->binop = NULL;
    cond->is_const = 0;
}

/* A parenthesis or a ?: arm is inside the operand, so + and - there
   are not further steps of the address. */
static int heir1_inside(LVALUE *lval)
{
    int saved = c_addroff_term;
    int k;

    c_addroff_term = 0;
    k = heir1(lval);
    c_addroff_term = saved;
    return k;
}

/* GNU ?: (N3804). An omitted middle operand reuses the condition value.
   The true path does not evaluate it again. */
static void conditional_true_arm(int omitted, LVALUE *cond, LVALUE *arm)
{
    if (omitted)
        *arm = *cond;
    else if (heir1_inside(arm))
        rvalue(arm);
}

/* Either arm can be the value. It is a wide string when one arm is.
   It is converted only when every wide arm was converted. A constant
   condition keeps only the live arm, so this is for the run-time form. */
static void merge_wide_arms(LVALUE *false_arm, const LVALUE *true_arm)
{
    int conv = 1;

    if (!false_arm->wide_lit && !true_arm->wide_lit) {
        false_arm->wide_lit = 0;
        false_arm->wide_conv = 0;
        false_arm->wide_elem = 0;
        return;
    }
    if (false_arm->wide_lit && !false_arm->wide_conv)
        conv = 0;
    if (true_arm->wide_lit && !true_arm->wide_conv)
        conv = 0;
    false_arm->wide_lit = 1;
    false_arm->wide_conv = conv;
}

/*
 * heir1a - conditional operator
 */
int heir1a(LVALUE* lval)
{
    char *before, *start;
    int falselab, endlab, skiplab;
    LVALUE lval2={0};
    int k;
    int omitted, sp;
    Kind kept;

    k = heir2a(lval);
    if (cmatch('?')) {
        int saved_uchar = c_uchar_cast;
        int cond_side_effects;

        /* Either arm can be widened to the other arm before the cast. */
        c_uchar_cast = 0;
        setstage(&before,&start);
        /* evaluate condition expression */
        if (k)
            rvalue(lval);
        /* The false arm's parse resets the flag the condition set. */
        cond_side_effects = lval->has_side_effect;
        omitted = rcmatch(':');

        if ( lval->is_const ) {

            if ( lval->const_val ) {
                // Only consider the true clause
                /* evaluate 'true' expression */
                if (!omitted) {
                    if (heir1_inside(lval))
                        rvalue(lval);
                }

                if ( lval->is_const ) {
                    clearstage(before, 0);
                }
                // Now we just need to swallow the false clause
                setstage(&before,&start);
                needchar(':');
                /* evaluate 'false' expression */
                if (heir1_inside(&lval2))
                    rvalue(&lval2);
                clearstage(before, 0);
            } else {
                // Only need to consider the false claus
                conditional_true_arm(omitted, lval, &lval2);
                clearstage(before,0);  // Dump true stage
                needchar(':');
                /* evaluate 'false' expression */
                if (heir1_inside(lval))
                    rvalue(lval);
                if ( lval->is_const ) {
                    clearstage(before, 0);
                }
            }
            retag_conditional(lval, &lval2);
            c_uchar_cast = saved_uchar;
            return k;
        }

        /* test condition, jump to false expression evaluation if necessary.
           ||/&& chains produce HL=0/1 via `vconst` with `binop = dummy`
           (see plunge.c::skim) and carry is NOT meaningful — must use
           the explicit zero-test path. Mirrors plunge.c::dropout's
           dual check. */
        if (check_lastop_was_testjump(lval) || lval->binop == dummy) {
            if (lval->binop == dummy) {
                lval->val_type = KIND_INT;
                lval->ltype = type_int;
            }
            /* The test of a float destroys it */
            kept = omitted && kind_is_floating(lval->val_type) ? lval->val_type : KIND_NONE;
            if (kept != KIND_NONE)
                gen_push_float(kept);
            sp = Zsp;
            testjump(lval, falselab = getlabel());
            if (kept != KIND_NONE)
                gen_pop_float(kept);
            /* evaluate 'true' expression */
            if (omitted)
                materialise_omitted_true(lval);
            conditional_true_arm(omitted, lval, &lval2);
            gen_jp_label(endlab = getlabel(), 0);
            postlabel(falselab);
            if (kept != KIND_NONE) {
                Zsp = sp;
                gen_drop_float(kept);
            }
        } else {
            jumpnc(falselab = getlabel());
            if (omitted)
                materialise_omitted_true(lval);
            conditional_true_arm(omitted, lval, &lval2);
            gen_jp_label(endlab = getlabel(), 0);
            postlabel(falselab);
        }
        needchar(':');
        /* evaluate 'false' expression */
        if (heir1_inside(lval))
            rvalue(lval);
        decay_far_array(lval);
        decay_far_array(&lval2);
        /* check types of expressions and widen if necessary */
        if (kind_is_decimal(lval2.val_type) && lval2.val_type != lval->val_type) {
            carry_arm_to_int(lval);
            zconvert_to_decimal(lval->val_type, lval2.val_type, lval->ltype->isunsigned);
            lval->val_type = lval2.val_type;
            lval->ltype = lval2.ltype;
            postlabel(endlab);
        } else if (lval2.val_type != lval->val_type && kind_is_decimal(lval->val_type)) {
            gen_jp_label(skiplab = getlabel(),0);
            postlabel(endlab);
            carry_arm_to_int(&lval2);
            zconvert_to_decimal(lval2.val_type, lval->val_type, lval2.ltype->isunsigned);
            postlabel(skiplab);
        } else if (arith_integer(&lval2) && arith_integer(lval)) {
            join_conditional(lval, &lval2, endlab);
        } else if (lval2.val_type == KIND_CPTR && lval->val_type != KIND_CPTR && lval->val_type != KIND_LONG) {
            /* one arm is a far pointer, the other is near: the result is far */
            carry_arm_to_int(lval);
            gen_conv_uint2long();
            lval->val_type = KIND_CPTR;
            lval->ltype = lval2.ltype;
            lval->ptr_type = lval2.ptr_type;
            postlabel(endlab);
        } else if (lval->val_type == KIND_CPTR && lval2.val_type != KIND_CPTR && lval2.val_type != KIND_LONG) {
            gen_jp_label(skiplab = getlabel(), 0);
            postlabel(endlab);
            carry_arm_to_int(&lval2);
            gen_conv_uint2long();
            postlabel(skiplab);
        } else if (lval2.val_type == KIND_LONG && lval->val_type != KIND_LONG) {
            widenintegers(&lval2, lval);
            lval->val_type = KIND_LONG;
            lval->ltype = lval->ltype->isunsigned ? type_ulong : type_long;
            postlabel(endlab);
        } else if (lval2.val_type != KIND_LONG && lval->val_type == KIND_LONG) {
            gen_jp_label(skiplab = getlabel(),0);
            postlabel(endlab);
            widenintegers(lval, &lval2);
            lval->val_type = KIND_LONG;
            lval->ltype = lval->ltype->isunsigned ? type_ulong : type_long;
            postlabel(skiplab);
        } else
            postlabel(endlab);
        /* result cannot be a constant, even if second expression is */
        lval->is_const = 0;
        /* Either arm can be the struct in far memory. */
        if (lval->ltype && lval->ltype->kind == KIND_STRUCT)
            lval->flags |= lval2.flags & FARACC;
        /* It is a value now: the carry is no longer that of a comparison in an arm. */
        lval->binop = NULL;
        /* The condition always runs, and both arms' evaluations are part
           of this expression even though the false arm's parse reset the
           flag the condition left. */
        lval->has_side_effect |= cond_side_effects | lval2.has_side_effect;
        merge_wide_arms(lval, &lval2);
        c_uchar_cast = saved_uchar;
        return 0;
    } else
        return k;
}

int heir2a(LVALUE* lval)
{
    return skim("||", eq0, jumpc, 1, 0, heir2b, lval);
}

int heir2b(LVALUE* lval)
{
    return skim("&&", testjump, jumpnc, 0, 1, heir2, lval);
}

/* Equality, relations, shifts, division and modulo read HL before docast.
   Clear the cast so a sum in the right operand widens. An inner cast
   sets the cast flag again for its own operand. */
static void plnge2a_wide(int (*heir)(LVALUE *lval), LVALUE *lval, LVALUE *lval2,
                         void (*oper)(LVALUE *lval), void (*doper)(LVALUE *lval),
                         void (*constoper)(LVALUE *lval, int64_t constval),
                         int (*dconstoper)(LVALUE *lval, double constval, int isrhs))
{
    int saved_uchar = c_uchar_cast;

    c_uchar_cast = 0;
    plnge2a(heir, lval, lval2, oper, doper, constoper, dconstoper);
    c_uchar_cast = saved_uchar;
}

int heir234(LVALUE* lval, int (*heir)(LVALUE *lval), char opch, void (*oper)(LVALUE *lval), void (*constoper)(LVALUE *lval, int64_t value))
{
    LVALUE lval2={0};
    int k;

    k = plnge1(heir, lval);
    blanks();
    if ((ch() != opch) || (nch() == '=') || (nch() == opch))
        return k;
    if (k)
        rvalue(lval);
    while (1) {
        if ((ch() == opch) && (nch() != '=') && (nch() != opch)) {
            inbyte();
            plnge2a(heir, lval, &lval2, oper, NULL, constoper, NULL);
        } else
            return 0;
    }
}

int heir2(LVALUE* lval)
{
    return heir234(lval, heir3, '|', zor, zor_const);
}

int heir3(LVALUE* lval)
{
    return heir234(lval, heir4, '^', zxor, zxor_const);
}

int heir4(LVALUE* lval)
{
    return heir234(lval, heir5, '&', zand, zand_const);
}

int heir5(LVALUE* lval)
{
    LVALUE lval2={0};
    int k;

    k = plnge1(heir6, lval);
    blanks();
    if ((streq(line + lptr, "==") == 0) && (streq(line + lptr, "!=") == 0))
        return k;
    if (k)
        rvalue(lval);
    while (1) {
        if (match("==")) {
            plnge2a_wide(heir6, lval, &lval2, zeq, zeq, zeq_const, NULL);
        } else if (match("!=")) {
            plnge2a_wide(heir6, lval, &lval2, zne, zne, zne_const, NULL);
        } else
            return 0;
    }
}

int heir6(LVALUE* lval)
{
    LVALUE lval2={0};
    int k;

    k = plnge1(heir7, lval);
    blanks();
    if (ch() != '<' && ch() != '>' && (streq(line + lptr, "<=") == 0) && (streq(line + lptr, ">=") == 0))
        return k;
    if (streq(line + lptr, ">>"))
        return k;
    if (streq(line + lptr, "<<"))
        return k;
    if (k)
        rvalue(lval);
    while (1) {
        if (match("<=")) {
            plnge2a_wide(heir7, lval, &lval2, zle, zle, zle_const, NULL);
        } else if (match(">=")) {
            plnge2a_wide(heir7, lval, &lval2, zge, zge, zge_const, NULL);
        } else if (ch() == '<' && nch() != '<') {
            inbyte();
            plnge2a_wide(heir7, lval, &lval2, zlt, zlt, zlt_const, NULL);
        } else if (ch() == '>' && nch() != '>') {
            inbyte();
            plnge2a_wide(heir7, lval, &lval2, zgt, zgt, zgt_const, NULL);
        } else
            return 0;
    }
}

int heir7(LVALUE* lval)
{
    LVALUE lval2={0};
    int k;

    k = plnge1(heir8, lval);
    blanks();
    if ((streq(line + lptr, ">>") == 0) && (streq(line + lptr, "<<") == 0))
        return k;
    if (streq(line + lptr, ">>="))
        return k;
    if (streq(line + lptr, "<<="))
        return k;
    if (k)
        rvalue(lval);
    while (1) {
        if ((streq(line + lptr, ">>") == 2) && (streq(line + lptr, ">>=") == 0)) {
            inbyte();
            inbyte();
            plnge2a_wide(heir8, lval, &lval2, asr, NULL, asr_const, NULL);
        } else if ((streq(line + lptr, "<<") == 2) && (streq(line + lptr, "<<=") == 0)) {
            inbyte();
            inbyte();
            plnge2a_wide(heir8, lval, &lval2, asl, NULL, asl_const, NULL);
        } else
            return 0;
    }
}

/* Double, float, _Float16 and _Accum (kind_is_decimal) convert an int
   and read HL. Integer + and - do not: their low byte stays in L. */
static int left_is_decimal(const LVALUE *v)
{
    if (kind_is_decimal(v->val_type))
        return 1;
    if (v->ltype && kind_is_decimal(v->ltype->kind))
        return 1;
    return 0;
}

/* Clear the cast while the right operand is parsed, then restore it.
   plnge2b and plnge2a return through here, including their early returns. */
static void plnge2b_if_decimal(int (*heir)(LVALUE *lval), LVALUE *lval, LVALUE *lval2,
                               void (*oper)(LVALUE *lval))
{
    int saved_uchar = c_uchar_cast;

    if (left_is_decimal(lval))
        c_uchar_cast = 0;
    plnge2b(heir, lval, lval2, oper);
    c_uchar_cast = saved_uchar;
}

static void plnge2a_if_decimal(int (*heir)(LVALUE *lval), LVALUE *lval, LVALUE *lval2,
                               void (*oper)(LVALUE *lval), void (*doper)(LVALUE *lval),
                               void (*constoper)(LVALUE *lval, int64_t constval),
                               int (*dconstoper)(LVALUE *lval, double constval, int isrhs))
{
    int saved_uchar = c_uchar_cast;

    if (left_is_decimal(lval))
        c_uchar_cast = 0;
    plnge2a(heir, lval, lval2, oper, doper, constoper, dconstoper);
    c_uchar_cast = saved_uchar;
}

int heir8(LVALUE* lval)
{
    LVALUE lval2={0};
    int k;


    k = plnge1(heir9, lval);
    blanks();
    if (ch() != '+' && ch() != '-')
        return k;
    if (nch() == '=')
        return k;
    /* This + or - is the next step of a static address. */
    if (c_addroff_term)
        return k;
    if (k)
        rvalue(lval);
    while (1) {
        if (cmatch('+')) {
            plnge2b_if_decimal(heir9, lval, &lval2, zadd);
        } else if (cmatch('-')) {
            plnge2b_if_decimal(heir9, lval, &lval2, zsub);
        } else
            return 0;
    }
}

/* One +/- operand of a static address. Shifts, bitwise operators
   and ?: stay in the operand, as they did when the tail was one
   constexpr. A + or - outside parentheses stays for the caller, so
   p - 1 - 1 is two steps and not a subtracted (1 - 1). */
int constexpr_term(double *val, Kind *type)
{
    char *before, *start;
    LVALUE lval = {0};
    int savesp = Zsp;
    int saved_term = c_addroff_term;

    setstage(&before, &start);
    c_addroff_term = 1;
    if (heir1a(&lval) && lval.ltype)
        rvalue(&lval);
    c_addroff_term = saved_term;
    *val = lval.const_val;
    if (type)
        *type = lval.ltype ? lval.ltype->kind : KIND_NONE;
    clearstage(before, 0);
    Zsp = savesp;
    if (!lval.is_const)
        errorfmt("Expecting constant expression", 0);
    return lval.is_const;
}

int heir9(LVALUE* lval)
{
    LVALUE lval2={0};
    int k;

    k = plnge1(heira, lval);
    blanks();
    if (ch() != '*' && ch() != '/' && ch() != '%')
        return k;
    if (nch() == '=')
        return k;
    if (k)
        rvalue(lval);
    while (1) {
        if (cmatch('*')) {
            plnge2a_if_decimal(heira, lval, &lval2, mult, mult, mult_const, mult_dconst);
        } else if (cmatch('/')) {
            plnge2a_wide(heira, lval, &lval2, zdiv, zdiv, zdiv_const, zdiv_dconst);
        } else if (cmatch('%')) {
            plnge2a_wide(heira, lval, &lval2, zmod, zmod, zmod_const, NULL);
        } else
            return 0;
    }
}

/*
 * perform lval manipulation for pointer dereferencing/array subscripting
 */

SYMBOL *deref(LVALUE* lval, char isaddr)
{
    Type *old_type = lval->ltype;

    lval->symbol = NULL;
    if ( ispointer(lval->ltype) && lval->ltype->ptr->kind == KIND_FUNC ) {
        return lval->symbol;
    }

    lval->ltype = lval->ltype->ptr;
    if ( !ispointer(lval->ltype) ) 
        lval->ptr_type = KIND_NONE;
    else
        lval->ptr_type = lval->ltype->ptr->kind;
    lval->val_type = lval->indirect_kind = lval->ltype->kind;

    if ( old_type->kind == KIND_CPTR || (old_type->kind != KIND_PTR && (lval->flags & FARACC) )  ) {
        lval->flags |= FARACC;
    } else {
        lval->flags &= ~FARACC;
    }

    return lval->symbol;
}

/* C90 unary + accepts an arithmetic operand. An enumeration is an
   integer type. Fixed-point and floating types stay. A pointer,
   including a decayed array or function, does not. */
static int unary_plus_arithmetic(Type *t)
{
    Kind k;

    if (t == NULL || ispointer(t))
        return 0;
    k = t->kind;
    if (k == KIND_FLOAT || k == KIND_ENUM)
        return 1;
    return kind_is_integer(k) || kind_is_floating(k) || kind_is_fixed(k);
}

/* ~ and unary minus promote a char to signed int before the operation.
   `(long)~(unsigned char)0` is -1. `-(unsigned char)200` is -200.
   A bit-field narrower than int promotes the same way. Width 16 stays. */
static void promote_unary_integer(LVALUE *lval)
{
    Kind kind;

    if (!lval || !lval->ltype || !kind_is_integer(lval->ltype->kind))
        return;
    kind = lval->ltype->kind;
    if (kind == KIND_CHAR
        || ((kind == KIND_INT || kind == KIND_SHORT)
            && lval->ltype->bit_size > 0 && lval->ltype->bit_size < 16)) {
        lval->val_type = KIND_INT;
        lval->ltype = type_int;
    }
}

/* ~ ! + - * and ++ yield a new value. The wide-string address does not
   survive them. & and a pointer cast keep it. */
static void drop_wide_lit(LVALUE *lval)
{
    lval->wide_lit = 0;
    lval->wide_conv = 0;
    lval->wide_elem = 0;
}

static int heira_impl(LVALUE *lval);

int heira(LVALUE *lval)
{
    int k;

    enter_heira_nest();
    k = heira_impl(lval);
    leave_heira_nest();
    return k;
}

static int heira_impl(LVALUE *lval)
{
    int k, j;
    LVALUE  cast_lval={0};
    int klptr;
    int save_fps_num;

    /* Cast check, little kludge here */
    save_fps_num = buffer_fps_num;
    buffer_fps_num = 0;
    if (rcmatch('(') ) {
        Type  *ctype;
        klptr = lptr;
        lptr++;
        /* `far` is a specifier. `(far + near)` is a sum and `(far * near)`
           is a product. A cast is an abstract type-name closed by `)`. */
        if ( ch() && (ctype = parse_abstract_type(')')) != NULL ) {
            needchar(')');
            cast_lval.cast_type = ctype;
            for ( j = 0; j < save_fps_num; j++ ) {
                 fprintf(buffer_fps[j],"%.*s",lptr-klptr,line+klptr);
            }
            buffer_fps_num = save_fps_num;
            if (!in_discarded_call_argument())
                diagnose_incomplete_array_cast(ctype);
            /* The operand is parsed next. An unsigned-char cast is visible
               to the + inside it; any other cast hides an outer one. */
            {
                int saved_uchar = c_uchar_cast;
                int saved_paren = c_uchar_cast_paren;
                int saved_call = c_uchar_cast_call;

                if (ctype->kind == KIND_CHAR && ctype->isunsigned
                    && !ispointer(ctype) && ctype->bit_size == 0
                    && !ctype->isbool) {
                    c_uchar_cast = 1;
                    c_uchar_cast_paren = paren_nest;
                    c_uchar_cast_call = call_nest;
                } else
                    c_uchar_cast = 0;
                k = heira(lval);
                c_uchar_cast = saved_uchar;
                c_uchar_cast_paren = saved_paren;
                c_uchar_cast_call = saved_call;
            }
            /* The cast's own type replaces the operand's below, hiding a
               volatile operand type from a later fold. Keep the read
               observable: mark the result the way 80cc's OP_CAST case
               recurses into is_side_effect_free(operand). */
            if (lval->ltype && lval->ltype->isvolatile)
                lval->has_side_effect = 1;
            /* A pointer or array cast converts a wide string only when
               that string is the operand. (char *)(L"AB"), (char *)&L"AB"[1]
               and (char *)(L"AB" + 1) do. A cast of 0 does not. An integer
               cast drops the address. */
            if ((ispointer(ctype) || ctype->kind == KIND_ARRAY) && lval->wide_lit)
                lval->wide_conv = 1;
            else if (!(ispointer(ctype) || ctype->kind == KIND_ARRAY))
                drop_wide_lit(lval);
            /* A value that still needs a load keeps one cast. Apply that
               cast, then apply this cast. The result is in the primary. */
            if (k == 1 && lval->cast_type) {
                rvalue(lval);
                docast(&cast_lval, lval);
                lval->symbol = NULL;
                lval->indirect_kind = KIND_NONE;
                return 0;
            }
            if ( k == 1 ) { /* Fetch, then cast the loaded value. */
                lval->cast_type = cast_lval.cast_type;
            } else {
                if (cast_lval.cast_type ) docast(&cast_lval, lval);
            }
            return k;
        } else {
            lptr = klptr;
        }
    }
    buffer_fps_num = save_fps_num;

    if (match("++")) {
        prestep(lval, 1, inc);
        drop_wide_lit(lval);
        return 0;
    } else if (match("--")) {
        prestep(lval, -1, dec);
        drop_wide_lit(lval);
        return 0;
    } else if (cmatch('~')) {
        if (heira(lval))
            rvalue(lval);
        drop_wide_lit(lval);
        if ( kind_is_floating(lval->val_type) )
            errorfmt("Unary ~ operator is not valid for floating point",1);
        if ( kind_is_fixed(lval->val_type) )
            errorfmt("Unary ~ operator is not valid for fixed point",1);
        promote_unary_integer(lval);
        com(lval);
        lval->const_val = (int64_t)~(uint64_t)lval->const_val;
        lval->hex_valid = 0;
        if (lval->int_const_valid)
            lval->int_const_val = ~lval->int_const_val;
        NormaliseIntegerConstant(lval);
        return 0;
    } else if (cmatch('!')) {
        int saved_uchar = c_uchar_cast;

        /* l_lneg tests HL. Clear the cast so the sum widens first.
           An inner cast sets the flag again for its own operand. */
        c_uchar_cast = 0;
        if (heira(lval))
            rvalue(lval);
        c_uchar_cast = saved_uchar;
        drop_wide_lit(lval);
        lneg(lval);
        lval->binop = lneg;
        lval->const_val = !lval->const_val;
        lval->hex_valid = 0;
        if (lval->int_const_valid)
            lval->int_const_val = lval->int_const_val ? 0 : 1;
        NormaliseIntegerConstant(lval);
        return 0;
    } else if (cmatch('+')) {
        /* Unary +. `++` was consumed above. Integral promotion only:
           char becomes signed int, and no operation is emitted.
           The operand has to be arithmetic; return as unary - and ~
           do once that is diagnosed. */
        if (heira(lval))
            rvalue(lval);
        drop_wide_lit(lval);
        promote_unary_integer(lval);
        if (!unary_plus_arithmetic(lval->ltype)) {
            errorfmt("Unary + operator is not valid for a non-arithmetic operand", 0);
            return 0;
        }
        NormaliseIntegerConstant(lval);
        return 0;
    } else if (cmatch('-')) {
        set_unary_minus(1);
        if (heira(lval))
            rvalue(lval);
        set_unary_minus(0);
        drop_wide_lit(lval);
        promote_unary_integer(lval);
        neg(lval);
        lval->const_val = -lval->const_val;
        if (lval->hex_valid)
            lval->hex_sign ^= 1;
        if (lval->int_const_valid)
            lval->int_const_val = (uint64_t)(0 - lval->int_const_val);
        NormaliseIntegerConstant(lval);
        return 0;
    } else if (cmatch('*')) { /* unary * */
        if (heira(lval))
            rvalue(lval);
        drop_wide_lit(lval);
        if (lval->ltype->ptr == NULL ) {
            errorfmt("Can't dereference", 0);
            junk();
            return 0;
        } else {
            /* `*fp` is the function, which decays back to the pointer already
               loaded: a value, with nothing more to read. `*` of a pointer
               to an array is that array: its address, not a load of the
               first element. Any other `*` gives an lvalue.
               deref() replaces the pointer type with the pointee. A
               volatile qualifier on the pointer would otherwise disappear
               before the fold guard looks. A pointer to a volatile object
               is marked when that object is read. */
            if (lval->ltype && lval->ltype->isvolatile)
                lval->has_side_effect = 1;
            int fn_ptr = ispointer(lval->ltype) && lval->ltype->ptr->kind == KIND_FUNC;
            deref(lval, NO);
            lval->is_const = 0;
            lval->const_val = 0;
            if (fn_ptr || lval->ltype->kind == KIND_ARRAY)
                return 0;
            return 1;
        }
    } else if (cmatch('&')) {
        /* & of a wide-string element is that string's address again.
           The element itself is not. */
        if (heira(lval) == 0) {
            if (lval->wide_elem) {
                lval->wide_lit = 1;
                lval->wide_conv = 0;
                lval->wide_elem = 0;
            }
            lval->ltype = make_pointer(lval->ltype);
            lval->ptr_type = lval->ltype->ptr->kind;
            lval->val_type = lval->ltype->kind = lval->flags & FARACC ? KIND_CPTR : KIND_PTR;
            return 0;
        }
        if (lval->wide_elem) {
            lval->wide_lit = 1;
            lval->wide_conv = 0;
            lval->wide_elem = 0;
        }
        lval->ltype = make_pointer(lval->ltype);
        lval->ptr_type = lval->ltype->ptr->kind;
        lval->val_type = lval->ltype->kind = lval->flags & FARACC ? KIND_CPTR : KIND_PTR;
        if (lval->symbol) {
            lval->symbol->isassigned = YES;
        }
        if (lval->indirect_kind)
            return 0;
        /* global & non-array */
        gen_address(lval->symbol);
        lval->indirect_kind = lval->symbol->ctype->kind;
        return 0;
    }

    k = heirb(lval);

    if (match("++")) {
        poststep(k, lval, 1, inc, dec);
        drop_wide_lit(lval);
        return 0;
    } else if (match("--")) {
        poststep(k, lval, -1, dec, inc);
        drop_wide_lit(lval);
        return 0;
    }
    return k;
}

/* C 6.5.2.3: a member of a const or volatile aggregate has that member's
   type with the qualifier. The qualifier sits on an array's element.
   The shared field type is left unchanged. */
static Type *qualify_member(Type *type, int isconst, int isvolatile)
{
    Type *copy;

    if (type == NULL)
        return NULL;
    if (type->kind == KIND_ARRAY) {
        copy = CALLOC(1, sizeof(*copy));
        *copy = *type;
        copy->ptr = qualify_member(type->ptr, isconst, isvolatile);
        return copy;
    }
    if (type->isconst >= isconst && type->isvolatile >= isvolatile)
        return type;
    copy = CALLOC(1, sizeof(*copy));
    *copy = *type;
    copy->isconst |= isconst;
    copy->isvolatile |= isvolatile;
    return copy;
}

/* A pointer's own const does not const-qualify the pointee:
   `struct S * const p` may still assign through p->x. */
static int member_parent_const(LVALUE *lval, Type *view)
{
    if (view == NULL)
        return 0;
    if (ispointer(view))
        return view->ptr && view->ptr->isconst;
    if (view->isconst)
        return 1;
    if (lval->cast_type == NULL && view->kind == KIND_STRUCT
        && lval->symbol && lval->symbol->isconst)
        return 1;
    return 0;
}

/* A pointer's own volatile qualifies the pointer read, not the pointee
   member. For `p->x` the aggregate is the pointee type. */
static int member_parent_volatile(Type *view)
{
    if (view == NULL)
        return 0;
    if (ispointer(view) || view->kind == KIND_ARRAY)
        return view->ptr && view->ptr->isvolatile;
    return view->isvolatile;
}

/* The index was pushed and the base address is in HL, or in DEHL
   when the base is a far pointer. Leave that base pushed and the
   index in HL. push and pop only: ex de,hl is not a gbz80 op. */
static void hoist_pushed_index(int wide)
{
    if (wide) {
        ol("push\tde");
        ol("push\thl");
        Zsp -= 4;
        ol("pop\tbc");
        ol("pop\tde");
        ol("pop\thl");
        Zsp += 6;
        ol("push\tde");
        ol("push\tbc");
        Zsp -= 4;
        return;
    }
    ol("push\thl");
    Zsp -= 2;
    ol("pop\tde");
    Zsp += 2;
    ol("pop\thl");
    Zsp += 2;
    ol("push\tde");
    Zsp -= 2;
}

/* Is what an index is added to a far address: the value of a far pointer, or an array in
   far memory? A near pointer that was read from far memory still has the far flag. */
static int is_far_base(LVALUE *lval)
{
    return lval->ltype->kind == KIND_CPTR || (!ispointer(lval->ltype) && (lval->flags & FARACC));
}

int heirb(LVALUE* lval)
{
    char *before, *start;
    char *before1, *start1;
    char sname[NAMESIZE];
    zdouble dval;
    int val, con, direct, k;
    // Kind valtype;
    char flags;
    SYMBOL* ptr = NULL;

    setstage(&before1, &start1);

    k = primary(lval);
    ptr = lval->symbol;
    blanks();
    if (ch() == '[' || ch() == '(' || ch() == '.' || (ch() == '-' && nch() == '>'))
        while (1) {
            if (cmatch('[')) {
                int savesp;
                Type *type = NULL;
                int comm = 0;
                LVALUE idx = {0};
                int idx_k = 0;

                /* `2[a]` is `*(2 + a)`. The integer is the index and
                   the bracketed pointer or array is the base. */
                if (lval->ltype && !ispointer(lval->ltype)
                    && lval->ltype->kind != KIND_ARRAY) {
                    LVALUE base = {0};

                    comm = 1;
                    idx = *lval;
                    idx_k = k;
                    /* A local's address is already in HL. Read the index
                       before the base replaces it, and keep that value. */
                    if (idx.is_const)
                        clearstage(before1, 0);
                    else {
                        if (idx_k)
                            rvalue(&idx);
                        carry_arm_to_int(&idx);
                        zpush();
                    }
                    k = heir1(&base);
                    if (base.ltype == NULL ||
                        (!ispointer(base.ltype) && base.ltype->kind != KIND_ARRAY)) {
                        errorfmt("Can't subscript", 0);
                        junk();
                        needchar(']');
                        return 0;
                    }
                    *lval = base;
                    ptr = lval->symbol;
                    /* The left index is still evaluated even when the
                       array/pointer is on the right. Its parse emitted
                       code or set the flag; keep that effect. */
                    lval->has_side_effect |= idx.has_side_effect;
                }
                if (k && ispointer(lval->ltype)) {
                    rvalue(lval);
                } else if (comm == 0 && !ispointer(lval->ltype) && lval->ltype->kind != KIND_ARRAY) {
                    errorfmt("Can't subscript", 0);
                    junk();
                    needchar(']');
                    return 0;
                }
                setstage(&before, &start);
                savesp = Zsp;
                if (comm && idx.is_const) {
                    con = 1;
                    dval = idx.const_val;
                    type = idx.ltype;
                } else if (comm) {
                    hoist_pushed_index(is_far_base(lval));
                    con = 0;
                    dval = 0;
                    type = idx.ltype;
                } else {
                    if (is_far_base(lval))
                        lpush();
                    else
                        zpush();
                    {
                        /* Keep the index's side-effect mark. The shared
                           parse also converts a comparison carry and
                           keeps the index path's top-level omissions. */
                        int index_side_effects = 0;

                        expression_parse(&con, &dval, NULL, NULL, &type,
                                         &index_side_effects, 0);
                        lval->has_side_effect |= index_side_effects;
                    }
                }
                // TODO: Check valtype
                val = dval;
                needchar(']');
                if (con) {
                    Zsp = savesp;
                    if ( val > lval->ltype->len && lval->ltype->len != -1 && lval->ltype->kind == KIND_ARRAY) {
                        warningfmt("unknown","Access of array at index %d is greater than size %d", val, lval->ltype->len);
                    }
                    /* A complete pointer-to-array is scaled by cscale as the
                       whole array. Keep this factor only while the array
                       size is not positive, or p[1] is scaled twice. */
                    if ( ispointer(lval->ltype) && lval->ltype->ptr->kind == KIND_ARRAY
                         && lval->ltype->ptr->size <= 0 && lval->ltype->ptr->ptr) {
                        val *= lval->ltype->ptr->size / lval->ltype->ptr->ptr->size;
                    }
                    cscale(lval->ltype, &val);
                    val += lval->offset;
                    if (ptr && ptr->storage == STKLOC && lval->ltype->kind == KIND_ARRAY &&  (ptr->ctype->kind != KIND_PTR && ptr->ctype->kind != KIND_CPTR)) {
                        /* constant offset to array on stack */
                        /* do all offsets at compile time */
                        clearstage(before1, 0);
                        lval->base_offset = getloc(ptr, val);
                        lval->offset = val;
                    } else if( lval->is_const ) {
                        /* Constant offset to a pointer constant.
                           int_const_val takes the same byte delta: a
                           later integer cast copies it back. */
                        int delta = val - lval->offset;

                        clearstage(before1, 0);
                        lval->const_val += delta;
                        if (lval->int_const_valid)
                            lval->int_const_val += (uint64_t)(int64_t)delta;
                        else
                            lval->int_const_val = (uint64_t)(int64_t)lval->const_val;
                        lval->int_const_valid = 1;
                        lval->offset = 0;
                    } else {
                        /* add constant offset to address in primary */
                        clearstage(before, 0);
                        lval->val_type = is_far_base(lval) ? KIND_CPTR : KIND_PTR;
                        zadd_const(lval, val  - lval->offset);
                        lval->offset = 0;
                    }
                } else {
                    /* non-constant subscript, calc at run time */
                    if ( ispointer(lval->ltype) && lval->ltype->ptr->kind == KIND_ARRAY) {
                        LVALUE tmp = {0};
                        tmp.ltype = type;
                        mult_const(&tmp,lval->ltype->ptr->size);
                    } else if (ispointer(lval->ltype) ) {
                        scale(lval->ltype->ptr->kind, lval->ltype->ptr->tag,
                              type != NULL && type->isunsigned);
                    } else if ( lval->ltype->kind == KIND_ARRAY ) {
                        LVALUE tmp = {0};
                        int    size;
                        tmp.val_type = KIND_INT;
                        tmp.ltype = type;
                        if ( lval->ltype->size != -1 ) {
                            size = lval->ltype->size / lval->ltype->len;
                        } else {
                            size = lval->ltype->ptr->size;
                        }
                        mult_const(&tmp,size);
                    } else {
                        scale(ptr->type, lval->ltype->tag,
                              type != NULL && type->isunsigned);
                    }
                    /* If near, then pop other side back, otherwise
                       extend the offset into de and do an add  */
                    if (is_far_base(lval)) {
                        zconvert_to_long(KIND_INT, type != NULL && type->isunsigned);
                        lval->val_type = KIND_CPTR;
                    } else {
                        zpop();
                    }
                    zadd(lval);
                    lval->is_const = 0;   /* Can no longer be constant */
                }
                ptr = deref(lval, YES);
                k = lval->ltype->kind == KIND_ARRAY ? 0 : 1;
                /* The element is not the string address. & restores it. */
                if (lval->wide_lit) {
                    lval->wide_elem = 1;
                    lval->wide_lit = 0;
                    lval->wide_conv = 0;
                }
            } else if (cmatch('(')) {
                Type *return_type = type_void;
                int   flags = 0;
                if ( ispointer(lval->ltype) ) {
                     if (k && lval->const_val == 0)
                        rvalue(lval);
                    // Functino pointer call
                    callfunction(NULL,lval->ltype);
                    return_type = lval->ltype->ptr->return_type;
                    if ( return_type == NULL ) {
                        return_type = lval->ltype->ptr;
                    }
                    flags = lval->ltype->ptr->flags;
                } else if ( lval->ltype->kind == KIND_FUNC ) {
                    // Normal function call
                    if ( ptr == NULL ) {
                        // However, we've turned it into a function pointer call
                        callfunction(NULL,make_pointer(lval->ltype));
                    } else {
                        callfunction(ptr,NULL);
                    }
                    return_type = lval->ltype->return_type;
                    flags = lval->ltype->flags;
                } else {
                    // No idea what you are doing, calling a non pointer
                    errorfmt("Calling a non-pointer function?",1);
                }
                /* sccz80 has no __pure__ tracking, so every call is a
                   side effect its consumers must not truncate. */
                lval->has_side_effect = 1;
                if ( return_type->kind == KIND_CHAR && flags & SDCCDECL) {
                    // We just called an SDCC function, we need to extend out to 16 bits, these names are wrong, but
                    // they do the right thing
                    if ( return_type->isunsigned ) {
                        gen_conv_uint2char();
                    } else {
                        gen_conv_sint2char();
                    }
                }
                lval->flags &= ~(CALLEE|FASTCALL|SMALLC);
                k = lval->is_const = lval->const_val = 0;
                lval->ltype = return_type;
                lval->ptr_type = KIND_NONE;
                lval->val_type = lval->ltype->kind;
                lval->symbol = NULL;
                drop_wide_lit(lval);
                // Function returing pointer
                if ( ispointer(lval->ltype) ) {
                    lval->val_type = lval->ltype->kind;
                    lval->ptr_type = lval->ltype->kind;
                    lval->indirect_kind = lval->ltype->kind;
                }
            }
            /* Handle structures... come in here with lval holding the previous
             * pointer to the struct thing..*/
            else if ((direct = cmatch('.')) || match("->")) {
                Type *str = lval->ltype;

                drop_wide_lit(lval);
                Type *member_type;
                int   name_result;
                int   bias = 0;
                int   parent_const;
                int   parent_volatile;
    
                if (lval->is_const)
                   vconst(lval->const_val);
                // If there's a cast active, then use the cast type
                if ( lval->cast_type ) {
                    str = lval->cast_type;
                }
                /* A member of a volatile aggregate, or through a pointer
                   to one, is a volatile read. Mark it before the member
                   lookup replaces the aggregate type: a consumer must
                   not truncate the load. The pointee qualifier is what
                   a deref sees, not the pointer's own: `struct S *
                   volatile p` reads the pointer volatile, not p->x. */
                parent_const = member_parent_const(lval, str);
                parent_volatile = member_parent_volatile(str);
                if (parent_volatile)
                    lval->has_side_effect = 1;
                name_result = symname(sname);
                if ( str->kind == KIND_PTR || str->kind == KIND_CPTR) {
                    if ( direct ) {
                        UT_string *us;
                        utstring_new(us);
                        utstring_printf(us,"Member reference to '%s' via '",name_result ? sname : "<unknown>");
                        type_describe(str,us);
                        utstring_printf(us,"' is a pointer; did you mean to use '->'?");
                        errorfmt("%s", 1, utstring_body(us));
                        utstring_free(us);
                        direct = 0;
                    }
                    str = str->ptr->tag;
                } else {
                    if ( direct == 0 ) {
                        UT_string *us;
                        utstring_new(us);
                        utstring_printf(us,"Member reference to '%s' via '",name_result ? sname : "<unknown>");
                        type_describe(str,us);
                        utstring_printf(us,"' is not a pointer; did you mean to use '.'?");
                        errorfmt("%s", 1, utstring_body(us));
                        utstring_free(us);
                        direct = 1;
                    }
                    str = str->tag;
                }

                if (str == NULL ) {
                    errorfmt("Non struct type can't take member", 1);
                    junk();
                    return 0;
                }
                if (name_result == 0 || (member_type = find_tag_field(str, sname, &bias)) == NULL) {
                    errorfmt("Unknown member: '%s' of struct '%s'", 1, sname, str->name);
                    junk();
                    return 0;
                }

                /*
                 * Here, we're trying to chase our member up, we have to be careful
                 * not to access via far methods near data..
                 */
                if (k && direct == 0) {
                    rvalue(lval);
                }

                /* A call, or an earlier member, leaves symbol and ptr null.
                   The arguments are evaluated even when debug is silent. */
                debug(DBG_FAR1, "prev=%s name=%s flags %d",
                      lval->symbol ? lval->symbol->name : "",
                      ptr ? ptr->name : "",
                      lval->flags);
                flags = member_type->flags;

                // We need to acccess via FARACC if:
                // 1. We're accessing via a cptr
                // 2. Our parent was FARACC
                if ( is_far_base(lval) ) {
                    flags |= FARACC;
                    lval->val_type = KIND_CPTR;
                }
                lval->flags = flags;
                zadd_const(lval, member_type->offset + bias);
	            lval->offset = member_type->offset + bias;
                lval->symbol = NULL;
                lval->ltype = parent_const || parent_volatile
                    ? qualify_member(member_type, parent_const, parent_volatile)
                    : member_type;
                lval->indirect_kind = lval->val_type = member_type->kind;
                lval->ptr_type = lval->is_const = lval->const_val = 0;
                lval->binop = NULL;
                if (ispointer(lval->ltype) || lval->ltype->kind == KIND_ARRAY) {
                    lval->ptr_type = lval->ltype->ptr->kind;
                }
                if (lval->ltype->kind == KIND_ARRAY || lval->ltype->kind == KIND_STRUCT ) {
                    k = 0;
                } else
                    k = 1;
            } else
                return k;
        }
    if (ptr && ptr->ctype->kind == KIND_FUNC) {
        gen_address(ptr);
        lval->symbol = NULL;  // TODO: Can we actually set it correctly here? - Needed for verification of func ptr arguments
        lval->ltype = ptr->ctype;
        lval->flags = ptr->flags;
        return 0;
    } else if ( ptr && ptr->ctype->flags & FARACC ) {
        lval->flags = FARACC;
    }
    return k;
}
