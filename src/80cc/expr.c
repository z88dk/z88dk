/*
 * cc4.c - fourth part of Small-C/Plus compiler
 *         routines for recursive descent
 *
 * $Id: expr.c,v 1.13 2016-03-29 13:39:44 dom Exp $
 *
 */


#include "ccdefs.h"
#include "tokeniser.h"

static int        heir1a(LVALUE *lval);
static int        heir2a(LVALUE *lval);
static int        heir2b(LVALUE *lval);
static int        heir234(LVALUE *lval, int (*heir)(LVALUE *lval), TokenKind tk_op, int ast_type);
static int        heir2(LVALUE *lval);
static int        heir3(LVALUE *lval);
static int        heir4(LVALUE *lval);
static int        heir5(LVALUE *lval);
static int        heir6(LVALUE *lval);
static int        heir7(LVALUE *lval);
static int        heir8(LVALUE *lval);
static int        heir9(LVALUE *lval);
static int        heirb(LVALUE *lval);
static SYMBOL    *complit_sym;     /* set while heirb() starts from a compound literal */
static SYMBOL    *deref(LVALUE *lval, char isaddr);
static Type      *qualify_member(Type *type, int isconst, int isvolatile);
static Type      *member_parent(Type *view);

/* A structure takes only a value of its own type (N3346); anything else is a constraint violation. */
void check_struct_compat(Type *to, Type *from, const char *what)
{
    Type *a = to->tag ? to->tag : to;
    Type *b = from->tag ? from->tag : from;

    if ( to->kind == KIND_STRUCT && from->kind == KIND_STRUCT && a != b )
        errorfmt("%s 'struct %s' from an expression of incompatible type 'struct %s'", 1, what, a->name, b->name);
}


struct nodepair *expression(int  *con, zdouble *val, Type **type)
{
    LVALUE lval={0};
    struct nodepair *pair = calloc(1,sizeof(*pair));

    if (heir1(&lval)) {
        rvalue(&lval);
    }
    *con = lval.is_const;
    *val = lval.const_val;
    *type = lval.ltype;

    pair->k = lval.ltype ? lval.ltype->kind : KIND_NONE;
    pair->node = lval.node;
    return pair;
}

/* A full expression, comma operator included, as a subscript takes: `a[i, j]` is `a[j]` with i evaluated first. Not a
   constant when there is a comma, so what the left operands do is kept. */
struct nodepair *comma_expression(int *con, zdouble *val, Type **type)
{
    array *chain = NULL;
    struct nodepair *pair;

    for (;;) {
        pair = expression(con, val, type);
        if (!cmatch(','))
            break;
        if (pair->node) {
            if (chain == NULL) chain = array_init(NULL);
            array_add(chain, pair->node);
        }
    }
    if (chain) {
        if (pair->node) {
            array_add(chain, pair->node);
            pair->node = ast_compound(chain);
        }
        *con = 0;
    }
    return pair;
}

int heir1(LVALUE* lval)
{
    LVALUE lval2={0}, lval3={0};
    int asttype;
    int k;

    k = plnge1(heir1a, lval);
    if (cmatch('=')) {
        if (k == 0 && !const_object_lvalue(lval)) {
            if ( lval->ltype->kind != KIND_STRUCT ) {
                needlval();
                return 0;
            }
        }
        if (heir1(&lval2))
            rvalue(&lval2);

        /* If it's a const, then load it with the right type */
        if ( lval2.is_const ) {
            lval2.val_type = lval->val_type;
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
            } else {
                check_struct_compat(lval->ltype, lval2.ltype, "Assigning to");
            }
        }
        if ( lval2.ltype->kind == KIND_VOID ) {
            warningfmt("void","Assigning from a void expression");
        }
        check_pointer_namespace(lval->ltype, lval2.ltype);

        if ( lval->ltype->isbool && lval2.node ) {
            /* A store to _Bool is 0 or 1. Arithmetic on a bool keeps
               that type, so b = b + 1 would otherwise store 2. */
            lval2.node = ast_to_bool(lval2.node);
            if ( lval2.is_const )
                lval2.const_val = lval2.const_val != 0;
        }
        if ( lval2.is_const) {
            check_assign_range(lval->ltype, lval2.const_val);
        }
        store(lval);
        lval2.node = near_to_far(lval->ltype, lval2.ltype, lval2.node);
        lval->node = ast_binop(OP_ASSIGN, lval->node, lval2.node);
        /* Carry the *target storage type* on the assignment so codegen
           knows the write width — for struct member writes the
           LHS expression simplifies to `(+ (lv=p) offset)` which has no
           recoverable storage type. lval->ltype is the lvalue type at
           the point of assignment (the member type for member access). */
        lval->node->type = lval->ltype;
        return 0;
    } else if (match("|=")) {
        asttype = OP_AOR;
    } else if (match("^=")) {
        asttype = OP_AXOR;
    } else if (match("&=")) {
        asttype = OP_AAND;
    } else if (match("+=")) {
        asttype = OP_AADD;
    } else if (match("-=")) {
        asttype = OP_ASUB;
    } else if (match("*=")) {
        asttype = OP_AMULT;
    } else if (match("/=")) {
        asttype = OP_ADIV;
    } else if (match("%=")) {
        asttype = OP_AMOD;
    } else if (match(">>=")) {
        asttype = OP_ASSHR;
    } else if (match("<<=")) {
        asttype = OP_ASSHL;
    } else
        return k;

    /* if we get here we have an oper= */
    if (k == 0 && !const_object_lvalue(lval)) {
        needlval();
        return 0;
    }
    lval3.symbol = lval->symbol;
    lval3.const_obj = lval->const_obj;
    lval3.ltype = lval->ltype;
    lval3.indirect_kind = lval->indirect_kind;
    lval3.flags = lval->flags;
    lval3.val_type = lval->val_type;
    lval3.offset = lval->offset;
    lval3.const_val = lval->const_val;
    lval3.is_const = lval->is_const;
    Node *compound_lvalue_node = lval->node;       /* the object, before it is read */
    int   split = needs_split_update(lval);
    Node *first = NULL, *target = NULL;
    if ( split ) {
        first = split_address(&lval->node, &target);
        rvalue(lval);
    } else
        rvalue_updated(lval);
    Node *compound_lhs_node = lval->node;
    if ( split || (lval3.ltype && lval3.ltype->isbool && !ast_has_side_effects(compound_lvalue_node)) ) {
        /* b op= x on a bool is b = (bool)(b op x): the result is 0 or 1 again. An
           address that is needed twice is written out the same way. */
        if ( target == NULL )
            target = ast_clone(compound_lvalue_node);

        if ( target ) {
            int plain;

            switch ( asttype ) {
            case OP_AADD:  plain = OP_ADD;  break;
            case OP_ASUB:  plain = OP_SUB;  break;
            case OP_AMULT: plain = OP_MULT; break;
            case OP_ADIV:  plain = OP_DIV;  break;
            case OP_AMOD:  plain = OP_MOD;  break;
            case OP_AOR:   plain = OP_OR;   break;
            case OP_AAND:  plain = OP_AND;  break;
            case OP_AXOR:  plain = OP_XOR;  break;
            case OP_ASSHR: plain = OP_SSHR; break;
            default:       plain = OP_SSHL; break;
            }
            if ( plain == OP_ADD || plain == OP_SUB )
                plnge2b(heir1, lval, &lval2, plain);
            else
                plnge2a(heir1, lval, &lval2, plain);
            lval->node = ast_binop(OP_ASSIGN, target,
                                   lval3.ltype->isbool ? ast_to_bool(lval->node) : lval->node);
            lval->node->type = lval3.ltype;
            lval->node = run_first(first, lval->node);
            lval->ltype = lval3.ltype;
            lval->val_type = lval3.val_type;
            lval->is_const = 0;
            store(&lval3);
            return 0;
        }
    }
    if (asttype == OP_AADD || asttype == OP_ASUB) {
        plnge2b(heir1, lval, &lval2, asttype == OP_AADD ? OP_ADD : OP_SUB);
        /* plnge2b builds a plain OP_ADD/OP_SUB whose LHS is `compound_lhs_node`
           (the deref'd lvalue) and RHS is lval2.node. For compound assigns we
           need the same (LHS,RHS) shape but tagged OP_AADD/OP_ASUB so the
           walker emits the store-back. Discard plnge2b's binop node and
           rebuild with the correct tag. */
        lval->node = ast_binop(asttype, compound_lhs_node, lval2.node);
    } else
        plnge2a(heir1, lval, &lval2, asttype);

    store(&lval3);
    return 0;
}

/*
 * heir1a - conditional operator
 */
int heir1a(LVALUE* lval)
{
    LVALUE lval2={0};
    int k;

    k = heir2a(lval);
    if (cmatch('?')) {
        Node *cond;
        Node *pre = NULL;           /* evaluates the first operand once, for `a ?: b` */

        if (k) rvalue(lval);
        cond = lval->node;          /* after rvalue, which makes the read; the arms overwrite it */

        if (rcmatch(':')) {
            /* GNU `a ?: b`: a if it is nonzero, else b, with a evaluated once. */
            Node *value = lval->node, *copy = NULL;

            ext_check("elvis", "gnu", "?: with the middle operand omitted");
            lval2 = *lval;
            if (is_side_effect_free(value) && (copy = ast_clone(value)) != NULL) {
                lval2.node = copy;
            } else {
                SYMBOL *tmp = declare_temp_local(lval->ltype);
                LVALUE  t1 = {0}, t2 = {0};

                if (tmp == NULL || lval->ltype->kind == KIND_STRUCT || lval->ltype->kind == KIND_ARRAY) {
                    errorfmt("?: with the middle operand omitted needs a scalar first operand inside a function", 1);
                } else {
                    pre = ast_binop(OP_ASSIGN, ast_local_var(tmp, tmp->name), value);
                    pre->type = lval->ltype;
                    if (primary_complit(&t1, tmp)) rvalue(&t1);
                    if (primary_complit(&t2, tmp)) rvalue(&t2);
                    cond = t1.node;
                    lval2 = t2;
                }
            }
            needchar(':');
        } else {
            /* TRUE branch into lval2, FALSE branch overwrites lval — same
               lval roles so subsequent decisions (and the resulting
               lval->ltype/val_type) reflect the FALSE arm. */
            if (heir1(&lval2)) rvalue(&lval2);
            needchar(':');
        }
        if (heir1(lval)) rvalue(lval);

        /* Set the result-promotion `val_type` / `ltype` on lval; the
           IR emits the actual conversion from the AST. */
        if (lval2.val_type != lval->val_type) {
            if (kind_is_decimal(lval2.val_type)) {
                /* promotion handled in walker; nothing to mutate */
            } else if (kind_is_decimal(lval->val_type)) {
                /* promotion handled in walker; nothing to mutate */
            } else if (lval2.val_type == KIND_LONG && lval->val_type != KIND_LONG) {
                widenintegers(&lval2, lval);
                lval->val_type = KIND_LONG;
                lval->ltype = lval->ltype->isunsigned ? type_ulong : type_long;
            } else if (lval->val_type == KIND_LONG && lval2.val_type != KIND_LONG) {
                widenintegers(lval, &lval2);
                lval->val_type = KIND_LONG;
                lval->ltype = lval->ltype->isunsigned ? type_ulong : type_long;
            }
        }

        if (lval2.val_type == KIND_CPTR && lval->val_type != KIND_CPTR) {
            lval->node = near_to_far(lval2.ltype, lval->ltype, lval->node);
            lval->ltype = lval2.ltype;
            lval->val_type = KIND_CPTR;
            lval->ptr_type = lval2.ptr_type;
        } else if (lval->val_type == KIND_CPTR && lval2.val_type != KIND_CPTR)
            lval2.node = near_to_far(lval->ltype, lval2.ltype, lval2.node);

        /* AST shape: (?: cond TRUE FALSE). lval2 holds the TRUE
           branch (parsed first), lval holds FALSE (parsed second). */
        lval->node = ast_conditional(cond, lval2.node, lval->node);
        if (pre) {
            array *seq = array_init(NULL);

            array_add(seq, pre);
            array_add(seq, lval->node);
            lval->node = ast_compound(seq);
        }
        lval->is_const = 0;
        return 0;
    } else
        return k;
}

int heir2a(LVALUE* lval)
{
    return skim(TK_LOR, heir2b, lval);
}

int heir2b(LVALUE* lval)
{
    return skim(TK_LAND, heir2, lval);
}

int heir234(LVALUE* lval, int (*heir)(LVALUE *lval), TokenKind tk_op, int ast_type)
{
    LVALUE lval2={0};
    int k;

    k = plnge1(heir, lval);
    /* Phase L3c-8d: tokeniser-driven entry — tk_op is one of
       TK_PIPE / TK_CARET / TK_AMP. The legacy `nch() == '='` and
       `nch() == opch` filters fold into the kind check since
       `|=` / `||` / `^=` / `&=` / `&&` are all distinct kinds. */
    if (tk_peek_kind_at_lptr() != tk_op) return k;
    if (k)
        rvalue(lval);
    while (1) {
        if (tk_match_kind_at_lptr(tk_op)) {
            plnge2a(heir, lval, &lval2, ast_type);
        } else
            return 0;
    }
}

int heir2(LVALUE* lval)
{
    return heir234(lval, heir3, TK_PIPE, OP_OR);
}

int heir3(LVALUE* lval)
{
    return heir234(lval, heir4, TK_CARET, OP_XOR);
}

int heir4(LVALUE* lval)
{
    return heir234(lval, heir5, TK_AMP, OP_AND);
}

int heir5(LVALUE* lval)
{
    LVALUE lval2={0};
    int k;

    k = plnge1(heir6, lval);
    /* Phase L3c-8f: tokeniser-driven entry. TK_EQ / TK_NE are the
       equality binops; no compound-form filter needed (the only
       overlap chars are `==` vs `=`, but TK_ASSIGN is a distinct
       kind). */
    {
        TokenKind kw = tk_peek_kind_at_lptr();
        if (kw != TK_EQ && kw != TK_NE) return k;
    }
    if (k)
        rvalue(lval);
    while (1) {
        if (tk_match_kind_at_lptr(TK_EQ)) {
            plnge2a(heir6, lval, &lval2, OP_EQ);
        } else if (tk_match_kind_at_lptr(TK_NE)) {
            plnge2a(heir6, lval, &lval2, OP_NE);
        } else
            return 0;
    }
}

int heir6(LVALUE* lval)
{
    LVALUE lval2={0};
    int k;

    k = plnge1(heir7, lval);
    /* Phase L3c-8c: tokeniser-driven entry — TK_LT / TK_GT / TK_LE
       / TK_GE are the comparison kinds; TK_SHL / TK_SHR / *_ASSIGN
       are distinct kinds and automatically excluded by kind check.
       Folds the legacy 4-streq-check filter into one. */
    {
        TokenKind kw = tk_peek_kind_at_lptr();
        if (kw != TK_LT && kw != TK_GT && kw != TK_LE && kw != TK_GE) return k;
    }
    if (k)
        rvalue(lval);
    while (1) {
        if (tk_match_kind_at_lptr(TK_LE)) {
            plnge2a(heir7, lval, &lval2, OP_LE);
        } else if (tk_match_kind_at_lptr(TK_GE)) {
            plnge2a(heir7, lval, &lval2, OP_GE);
        } else if (tk_match_kind_at_lptr(TK_LT)) {
            plnge2a(heir7, lval, &lval2, OP_LT);
        } else if (tk_match_kind_at_lptr(TK_GT)) {
            plnge2a(heir7, lval, &lval2, OP_GT);
        } else
            return 0;
    }
}

int heir7(LVALUE* lval)
{
    LVALUE lval2={0};
    int k;

    k = plnge1(heir8, lval);
    /* Phase L3c-8c: TK_SHL / TK_SHR are the shift binops;
       TK_SHL_ASSIGN / TK_SHR_ASSIGN are distinct kinds and excluded
       by the equality check below. */
    {
        TokenKind kw = tk_peek_kind_at_lptr();
        if (kw != TK_SHL && kw != TK_SHR) return k;
    }
    if (k)
        rvalue(lval);
    while (1) {
        if (tk_match_kind_at_lptr(TK_SHR)) {
            plnge2a(heir8, lval, &lval2, OP_SSHR);
        } else if (tk_match_kind_at_lptr(TK_SHL)) {
            plnge2a(heir8, lval, &lval2, OP_SSHL);
        } else
            return 0;
    }
}

int heir8(LVALUE* lval)
{
    LVALUE lval2={0};
    int k;


    k = plnge1(heir9, lval);
    /* Phase L3c-8a: tokeniser-driven entry check. TK_PLUS / TK_MINUS
       are the single-char forms; TK_INC / TK_DEC / TK_PLUS_ASSIGN /
       TK_MINUS_ASSIGN are distinct kinds and automatically excluded
       — folds in the legacy `nch() == '='` skip plus the `++`/`--`
       cases that aren't a binop entry. */
    {
        TokenKind kw = tk_peek_kind_at_lptr();
        if (kw != TK_PLUS && kw != TK_MINUS) return k;
    }
    if (k)
        rvalue(lval);
    while (1) {
        if (cmatch('+')) {
            plnge2b(heir9, lval, &lval2, OP_ADD);
        } else if (cmatch('-')) {
            plnge2b(heir9, lval, &lval2, OP_SUB);
        } else
            return 0;
    }
}

int heir9(LVALUE* lval)
{
    LVALUE lval2={0};
    int k;

    k = plnge1(heira, lval);
    /* Phase L3c-8a: tokeniser-driven entry check. TK_STAR / TK_SLASH
       / TK_PERCENT are the binop forms; TK_STAR_ASSIGN etc. are
       distinct kinds — automatically excluded by the kind check. */
    {
        TokenKind kw = tk_peek_kind_at_lptr();
        if (kw != TK_STAR && kw != TK_SLASH && kw != TK_PERCENT) return k;
    }
    if (k)
        rvalue(lval);
    while (1) {
        if (cmatch('*')) {
            plnge2a(heira, lval, &lval2, OP_MULT);
        } else if (cmatch('/')) {
            plnge2a(heira, lval, &lval2, OP_DIV);
        } else if (cmatch('%')) {
            plnge2a(heira, lval, &lval2, OP_MOD);
        } else
            return 0;
    }
}

/*
 * perform lval manipulation for pointer dereferencing/array subscripting
 */

/* The tree of a ?: or a comma has no type while it is parsed, and a call has that of its
   function. Give a far pointer its type before it is followed, or the object is taken to
   be near. A comma never gets one later, and a store through it needs the type. */
static void keep_pointer_type(LVALUE *lval)
{
    Node *n = lval->node;
    int   call = n && (n->ast_type == AST_FUNC_CALL || n->ast_type == AST_FUNCPTR_CALL);

    if (n && (n->type == NULL || call) && ispointer(lval->ltype)
        && (lval->ltype->kind == KIND_CPTR || n->ast_type == AST_COMPOUND_STMT))
        n->type = lval->ltype;
}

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

/* `&x`, once lval has the pointer type. The tree is typed from it: for `&a[1]` the
   operand is `a + 2`, which has the type of the whole array, and `&a[3] - &a[1]`
   was divided by that. */
static Node *address_node(LVALUE *lval, int is_lvalue)
{
    Node *addr;
    Kind  of = lval->ltype->ptr->kind;

    if (lval->node == NULL)
        return NULL;
    /* An object at a fixed address, `&((struct S *)0x4000)->b`: the tree is a number,
       and that is the address. `&5` is no object, and is refused later. */
    if (is_lvalue || of == KIND_ARRAY || of == KIND_STRUCT) {
        lval->node = ast_fold_constants(lval->node);
        if (lval->node->ast_type == AST_LITERAL)
            return ast_cast(lval->ltype, lval->node);
    }
    /* the first member of `&s`, and a __banked object, which is an address already */
    if (is_lvalue || of == KIND_ARRAY || of == KIND_STRUCT) {
        Node *n = lval->node;

        while (n->ast_type == OP_ADD && n->right->ast_type == AST_LITERAL && n->right->zval == 0)
            n = n->left;
        if (n->ast_type == OP_ADDR)
            lval->node = n->operand;
    }
    /* the object of `*(a + 1)`, where the sum is cast to a pointer to an element */
    if (is_lvalue && lval->node->ast_type == OP_CAST && ispointer(lval->node->type))
        return ast_cast(lval->ltype, lval->node);
    addr = ast_uop(OP_ADDR, lval->node);
    addr->type = lval->ltype;
    return addr;
}

int heira(LVALUE *lval)
{
    int k;
    LVALUE  cast_lval={0};
    int klptr;

    /* Cast check, little kludge here */
    if (rcmatch('(') ) {
        Type  *ctype;
        int    is_static = 0;
        klptr = lptr;
        lptr++;
        /* C23: a compound literal may name a storage class, `(static int){5}`; static makes it a static object */
        if ( tk_peek_kw_at_lptr() == KW_STATIC ) {
            swallow(KW_STATIC);
            is_static = 1;
        }
        if ( tk_peek_kind_at_lptr() != TK_EOF && (ctype = parse_expr_type()) != NULL ) {
            needchar(')');
            diagnose_incomplete_array_cast(ctype);
            if ( is_static && !rcmatch('{') ) {
                errorfmt("A storage class is only allowed in a compound literal", 1);
                is_static = 0;
            }
            if ( rcmatch('{') ) {
                /* C99 compound literal: (type){ initialiser } */
                if ( ctype->kind == KIND_STRUCT || ctype->kind == KIND_ARRAY || is_static || currfn == NULL ) {
                    complit_sym = declare_compound_literal(ctype, is_static);
                    if ( complit_sym == NULL )
                        return 0;
                    return heirb(lval);
                }
                /* A scalar: (int){5} is just 5 */
                needchar('{');
                k = heir1(lval);
                if ( k ) rvalue(lval);
                cmatch(',');
                needchar('}');
                cast_lval.cast_type = ctype;
                docast(&cast_lval, lval);
                return 0;
            }
            cast_lval.cast_type = ctype;
            k = heira(lval);
            /* C2y (Slay Some Earthly Demons XVI): the value of an lvalue of incomplete type, other than
               an array, is never needed. `(void)*p` would be the only thing to need it here; `&*p` is fine. */
            if ( ctype->kind == KIND_VOID && k == 1 && lval->ltype
                 && lval->ltype->kind == KIND_STRUCT && lval->ltype->tag && lval->ltype->tag->weak ) {
                errorfmt("The value of an lvalue of incomplete type 'struct %s' is never needed", 1, lval->ltype->tag->name);
            }
            if ( k == 1 && lval->cast_type ) {
                /* Nested cast on an lvalue operand (`(long long)(int)x`): the
                   inner cast was deferred onto the single cast_type slot, to be
                   applied by rvalue() AFTER the lvalue is dereferenced. A bare
                   `lval->cast_type = outer` would clobber it and lose the inner
                   narrowing. Resolve the inner cast properly first — rvalue()
                   derefs the lvalue and applies the deferred inner cast — then
                   apply the outer cast to that rvalue. The result is an rvalue
                   (a cast is never an lvalue), so return 0. */
                rvalue(lval);                       /* OP_DEREF + inner docast */
                if (cast_lval.cast_type) docast(&cast_lval, lval);
                return 0;
            }
            if ( k == 1 ) {
                lval->cast_type = cast_lval.cast_type;
            } else {
                if (cast_lval.cast_type ) docast(&cast_lval, lval);
            }
            return k;
        } else {
            lptr = klptr;
        }
    }

    if (match("++")) {
        prestep(lval, OP_PRE_INC);
        return 0;
    } else if (match("--")) {
        prestep(lval, OP_PRE_DEC);
        return 0;
    } else if (cmatch('~')) {
        if (heira(lval))
            rvalue(lval);
        if ( kind_is_floating(lval->val_type) )
            errorfmt("Unary ~ operator is not valid for floating point",1);
        if ( kind_is_fixed(lval->val_type) )
            errorfmt("Unary ~ operator is not valid for fixed point",1);
        lval->node = ast_uop(OP_COMP, lval->node);
        lval->const_val = (int64_t)~(uint64_t)lval->const_val;
        return 0;
    } else if (cmatch('!')) {
        if (heira(lval))
            rvalue(lval);
        lval->const_val = !lval->const_val;
        lval->node = ast_uop(OP_LNEG, lval->node);
        /* `!x` always yields int (C §6.5.3.3). Reset the lvalue type so a
           surrounding expression doesn't inherit the operand's signedness
           — `!ui * -1 < 0` must compare SIGNED (else -1 reads as 0xffff
           and the `<0` is false). */
        lval->ltype = type_int;
        lval->val_type = KIND_INT;
        if (lval->node) lval->node->type = type_int;
        return 0;
    } else if (cmatch('+')) {
        /* the value, promoted: no lvalue and never narrower than an int */
        if (heira(lval))
            rvalue(lval);
        if ( lval->ltype == NULL || lval->ltype->ptr || lval->ltype->kind == KIND_STRUCT
             || lval->ltype->kind == KIND_VOID || lval->ltype->kind == KIND_FUNC ) {
            errorfmt("Unary + needs an arithmetic operand", 1);
            return 0;
        }
        if ( kind_is_integer(lval->ltype->kind) && lval->ltype->size == 1 ) {
            cast_lval.cast_type = type_int;
            docast(&cast_lval, lval);
        }
        lval->symbol = NULL;
        return 0;
    } else if (cmatch('-')) {
        if (heira(lval))
            rvalue(lval);
        lval->const_val = -lval->const_val;
        /* OP_NEG, not OP_LNEG: this is unary minus (`-x`), not logical not. */
        lval->node = ast_uop(OP_NEG, lval->node);
        return 0;
    } else if (cmatch('*')) { /* unary * */
        if (heira(lval))
            rvalue(lval);
        if (lval->ltype->ptr == NULL ) {
            errorfmt("Can't dereference", 0);
            junk();
            return 0;
        } else {
            /* `*fp` is the function, which decays back to the pointer already
               loaded: a value, with nothing more to read. Any other `*` gives
               an lvalue, and a call through it loads the pointer it holds. */
            int fn_ptr = ispointer(lval->ltype) && lval->ltype->ptr->kind == KIND_FUNC;
            keep_pointer_type(lval);
            deref(lval, NO);
            lval->is_const = 0;
            lval->const_val = 0;
            /* `*p` of a pointer to an array is that array: its address, not a load */
            if (fn_ptr || lval->ltype->kind == KIND_ARRAY) return 0;
        }
        /* No OP_DEREF wrap here: the rvalue(lval) above already added one
           when it loaded the operand's pointer value, and the next rvalue()
           call (when *p is consumed as a value) will add another, giving
           OP_DEREF(OP_DEREF(p)) — exactly two emits. An extra wrap here
           would produce three OP_DEREFs and a duplicate load. */
        return 1; /* dereferenced pointer is lvalue */
    } else if (cmatch('&')) {
        int  keep = 0;

        /* `&n` of a constant object is the address of the object, not of its value */
        (void)tk_peek_kind_at_lptr();
        for ( int i = 0; ; i++ ) {
            Token *tok = tk_peek(current_tokeniser, i);

            if ( tok && tok->kind == TK_LPAREN )
                continue;
            keep = tok && tok->kind == TK_IDENT && tok->text && find_const_object(tok->text) != NULL;
            break;
        }
        primary_keep_object = keep;
        k = heira(lval);
        primary_keep_object = 0;
        if (k == 0) {
            if (lval->node && lval->node->ast_type == AST_STR_LIT && lval->ltype->kind == KIND_PTR && lval->node->ival)
                lval->ltype = make_array(lval->ltype->ptr, (int)lval->node->ival);
            lval->ltype = make_pointer(lval->ltype);
            lval->ptr_type = lval->ltype->ptr->kind;
            lval->val_type = lval->ltype->kind = lval->flags & FARACC ? KIND_CPTR : KIND_PTR;
            if (lval->val_type == KIND_CPTR) lval->ltype->size = 3;
            /* Wrap with OP_ADDR so the AST records that this expression
               yields an address rather than the value of the underlying
               lvalue. Legacy emit doesn't change here (heira's result is
               already an address), but the AST shape would otherwise be
               indistinguishable from an rvalue use. */
            lval->node = address_node(lval, 0);
            return 0;
        }
        lval->ltype = make_pointer(lval->ltype);
        lval->ptr_type = lval->ltype->ptr->kind;
        lval->val_type = lval->ltype->kind = lval->flags & FARACC ? KIND_CPTR : KIND_PTR;
        if (lval->val_type == KIND_CPTR) lval->ltype->size = 3;
        if (lval->symbol) {
            lval->symbol->isassigned = YES;
        }
        if (lval->indirect_kind) {
            /* Local-variable / deref'd pointer case: address-of doesn't
               emit anything (the address is already what an lvalue
               denotes), but the AST should still wrap with OP_ADDR so
               the shape is unambiguous. */
            lval->node = address_node(lval, 1);
            return 0;
        }
        /* global & non-array */
        lval->indirect_kind = lval->symbol->ctype->kind;
        lval->node = address_node(lval, 1);
        return 0;
    }

    k = heirb(lval);

    if (match("++")) {
        poststep(k, lval, OP_POST_INC);
        return 0;
    } else if (match("--")) {
        poststep(k, lval, OP_POST_DEC);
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

/* The aggregate a member is taken from, for its qualifiers. Those of a pointer do not
   apply to what it points to: `struct S * const p` may still assign through p->x. */
static Type *member_parent(Type *view)
{
    return view != NULL && (ispointer(view) || view->kind == KIND_ARRAY) ? view->ptr : view;
}

/* `p++->x`, `p--[1]`: the step is not the end of the postfix expression */
static int step_then_postfix(void)
{
    TokenKind kw = tk_peek_kind_at_lptr();
    Token    *next;

    if (kw != TK_INC && kw != TK_DEC)
        return 0;
    next = tk_peek(current_tokeniser, 1);
    return next && (next->kind == TK_LBRACK || next->kind == TK_LPAREN || next->kind == TK_DOT || next->kind == TK_ARROW);
}

int heirb(LVALUE* lval)
{
    char sname[NAMESIZE];
    zdouble dval;
    int val, con, direct, k;
    // Kind valtype;
    char flags;
    SYMBOL* ptr = NULL;


    if ( complit_sym ) {
        k = primary_complit(lval, complit_sym);
        complit_sym = NULL;
    } else {
        k = primary(lval);
    }
    ptr = lval->symbol;
    /* Phase L3c-8e: postfix dispatcher. TK_ARROW is its own kind
       (not TK_MINUS+TK_GT), so the legacy `ch() == '-' && nch() ==
       '>'` two-char check collapses into one kind comparison. */
    {
        TokenKind kw = tk_peek_kind_at_lptr();
        if (kw != TK_LBRACK && kw != TK_LPAREN && kw != TK_DOT && kw != TK_ARROW && !step_then_postfix())
            goto postfix_done;
    }
    while (1) {
            if ( step_then_postfix() ) {
                poststep(k, lval, match("++") ? OP_POST_INC : (match("--"), OP_POST_DEC));
                ptr = lval->symbol = NULL;
                lval->offset = 0;
                k = 0;
            }
            /* `((int *)i)[2]`, `((fn_t)v)(4)`: the cast makes the pointer that is used */
            if ( k && lval->cast_type && ispointer(lval->cast_type) && lval->ltype->kind != KIND_FUNC
                 && (rcmatch('[') || rcmatch('(')) ) {
                rvalue(lval);
                k = 0;
            }
            if (cmatch('[')) {
                Type *type;
                Node *swapped = NULL;       /* the index of `i[a]`, read before the array */

                if ( kind_is_integer(lval->ltype->kind) ) {
                    LVALUE base = {0};

                    if ( k ) rvalue(lval);
                    k = heir1(&base);
                    if ( k && base.cast_type ) {
                        rvalue(&base);
                        k = 0;
                    }
                    if ( ispointer(base.ltype) || base.ltype->kind == KIND_ARRAY ) {
                        swapped = lval->node;
                        con = lval->is_const;
                        dval = lval->const_val;
                        *lval = base;
                        ptr = lval->symbol;
                    } else
                        k = 0;
                }
                if (k && ispointer(lval->ltype)) {
                    rvalue(lval);
                } else if ( !ispointer(lval->ltype) && lval->ltype->kind != KIND_ARRAY) {
                    errorfmt("Can't subscript", 0);
                    junk();
                    needchar(']');
                    return 0;
                }
                keep_pointer_type(lval);
                Node *array_node = lval->node;  /* the array/pointer being indexed */
                struct nodepair *idx_pair = swapped ? NULL : comma_expression(&con, &dval, &type);
                Node *idx_node = idx_pair ? idx_pair->node : swapped;
                val = dval;
                needchar(']');
                if (con) {
                    if ( val > lval->ltype->len && lval->ltype->len != -1 && lval->ltype->kind == KIND_ARRAY) {
                        warningfmt("unknown","Access of array at index %d is greater than size %d", val, lval->ltype->len);
                    }
                    if ( ispointer(lval->ltype) && lval->ltype->ptr->kind == KIND_ARRAY) {
                        val *= lval->ltype->ptr->size / lval->ltype->ptr->ptr->size;
                    }
                    cscale(lval->ltype, &val);
                    val += lval->offset;
                    if (ptr && ptr->storage == STKLOC && lval->ltype->kind == KIND_ARRAY &&  (ptr->ctype->kind != KIND_PTR && ptr->ctype->kind != KIND_CPTR)) {
                        /* Constant offset to an array on the stack. Add only the
                           INDEX part: `val` had lval->offset folded into it just
                           above, and that offset is ALREADY in lval->node — the
                           member step (`.blah`) emitted its own OP_ADD for it, and
                           so did any earlier subscript. Adding `val` whole counted
                           it twice, so `s.blah[i]` on a LOCAL struct addressed
                           2*offsetof(blah) + i*elem: `struct x { int a; char c;
                           struct y blah[3]; }` put blah at 6 instead of 3, and
                           blah[2] then read two bytes past the end of the struct.
                           The two branches below already compensate this way. */
                        if (array_node) {
                            lval->node = ast_binop(OP_ADD, array_node,
                                                   ast_literal(type_int, val - lval->offset));
                        }
                        lval->offset = val;
                    } else if( lval->is_const ) {
                        /* Constant offset to cast to pointer constant. The code is
                           made from the tree, so it takes the offset too. */
                        if (array_node)
                            lval->node = ast_binop(OP_ADD, array_node,
                                                   ast_literal(type_int, val - lval->offset));
                        lval->const_val += (val - lval->offset);
                        lval->offset = 0;
                    } else {
                        /* add constant offset to address in primary */
                        lval->node = ast_binop(OP_ADD, lval->node, ast_literal(type_int, val-lval->offset));
                        lval->offset = 0;
                    }
                } else {
                    lval->is_const = 0;   /* Can no longer be constant */
                    /* Capture the runtime index in the AST: arr[i] becomes
                       `(+ arr (* i elem_size))`. The OP_MULT scale was
                       scaled at parse time so the IR sees a plain
                       byte-offset OP_ADD. ast_fold_constants
                       collapses `i * 1` and `i * 0` on its own. */
                    if (array_node && idx_node) {
                        int elem = 1;
                        if (lval->ltype) {
                            if (ispointer(lval->ltype) && lval->ltype->ptr) {
                                /* #278: scale = sizeof(*ptr). For
                                   `int(*)[16]` that's sizeof(int[16])
                                   = N*sizeof(int); for `int*` it's
                                   sizeof(int). The earlier
                                   `(ptr->size / ptr->len) * ptr->ptr->size`
                                   formula computed `inner_elem *
                                   inner_inner_elem` (= 4 for the 2D
                                   case) which silently miscompiled
                                   `m[i][j]` when `m` was a 2D-array
                                   parameter. */
                                elem = lval->ltype->ptr->size;
                            } else if (lval->ltype->kind == KIND_ARRAY
                                       && lval->ltype->ptr) {
                                /* True array — the size/len arithmetic
                                   below works when both are known, but
                                   `extern T x[]` (incomplete) leaves
                                   len == -1 and size == 0. The element
                                   type's own size is always reliable,
                                   so use it directly. */
                                elem = lval->ltype->ptr->size;
                            } else if (lval->ltype->size > 0
                                       && lval->ltype->len > 0) {
                                elem = lval->ltype->size / lval->ltype->len;
                            }
                        }
                        Node *scaled = idx_node;
                        if (elem > 1) {
                            scaled = ast_binop(OP_MULT, idx_node,
                                ast_literal(type_int, (zdouble)elem));
                        }
                        lval->node = ast_binop(OP_ADD, array_node, scaled);
                    }
                }
                ptr = deref(lval, YES);
                k = lval->ltype->kind == KIND_ARRAY ? 0 : 1;
            } else if (cmatch('(')) {
                Type *return_type = type_void;
                if ( ispointer(lval->ltype) ) {
                     if (k && lval->const_val == 0)
                        rvalue(lval);
                    /* Function pointer call: stash the callee expression
                       (lval->node so far) on the AST_FUNCPTR_CALL node so the
                       walker can re-emit it. callfunction() returns a fresh
                       AST node and only fills in args+sym; we set callee
                       afterwards. */
                    Node *callee_expr = lval->node;
                    lval->node = callfunction(NULL,lval->ltype);
                    if (lval->node) lval->node->callee = callee_expr;
                    return_type = lval->ltype->ptr->return_type;
                    if ( return_type == NULL ) {
                        return_type = lval->ltype->ptr;
                    }
                } else if ( lval->ltype->kind == KIND_FUNC ) {
                    // Normal function call
                    if ( ptr == NULL ) {
                        /* We've turned it into a function pointer call —
                           same callee-stashing logic as above. */
                        Node *callee_expr = lval->node;
                        lval->node = callfunction(NULL,make_pointer(lval->ltype));
                        if (lval->node) lval->node->callee = callee_expr;
                    } else {
                        lval->node = callfunction(ptr,NULL);
                    }
                    return_type = lval->ltype->return_type;
                    if (ptr && lval->node && lval->node->type
                        && strcmp(ptr->name, "__builtin_expect") == 0)
                        return_type = lval->node->type;
                } else {
                    // No idea what you are doing, calling a non pointer
                    errorfmt("Calling a non-pointer function?",1);
                }
                /* SDCC char-return widening: the IR handles the
                   conversion via the result-type / OP_CAST chain. */
                lval->flags &= ~(CALLEE|FASTCALL|SMALLC);
                k = lval->is_const = lval->const_val = 0;
                lval->ltype = return_type;
                lval->ptr_type = KIND_NONE;
                lval->val_type = lval->ltype->kind;
                lval->symbol = NULL;
                // Function returing pointer
                if ( ispointer(lval->ltype) ) {
                    lval->val_type = lval->ltype->kind;
                    lval->ptr_type = lval->ltype->kind;
                    lval->indirect_kind = lval->ltype->kind;
                }
            }
            /* Handle structures... come in here with lval holding the previous
             * pointer to the struct thing..*/
            else if ((direct = cmatch('.')) || tk_match_kind_at_lptr(TK_ARROW)) {
                Type *str = lval->ltype;
                Type *member_type;
                int   name_result;
                Type *parent;
                int   parent_const, parent_volatile;

                // If there's a cast active, then use the cast type
                if ( lval->cast_type ) {
                    str = lval->cast_type;
                }
                /* Before member lookup drops the aggregate type. */
                parent = member_parent(str);
                parent_const = parent && parent->isconst;
                parent_volatile = parent && parent->isvolatile;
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
                } else if ( direct == 0 && str->kind == KIND_ARRAY ) {
                    str = str->ptr->tag;        /* `a->x` is `a[0].x` */
                } else {
                    if ( direct == 0 ) {
                        UT_string *us;
                        utstring_new(us);
                        utstring_printf(us,"Member reference to '%s' via '",name_result ? sname : "<unknown>");
                        type_describe(str,us);
                        utstring_printf(us,"' is not a pointer; did you mean to use '.'?");
                        errorfmt("%s", 1, utstring_body(us));
                        utstring_free(us);
                        direct = 0;
                        direct = 1;
                    }
                    str = str->tag;
                }

                if (str == NULL ) {
                    errorfmt("Non struct type can't take member", 1);
                    junk();
                    return 0;
                }
                if ( str->weak ) {
                    errorfmt("Member reference to '%s' of incomplete type '%s %s'", 1, sname, str->isstruct ? "struct" : "union", str->name);
                    junk();
                    return 0;
                }
                if (name_result == 0 || (member_type = find_tag_field(str, sname)) == NULL) {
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
                if (direct == 0)
                    keep_pointer_type(lval);

                /* A call, or an earlier member, leaves symbol and ptr null.
                   The arguments are evaluated even when debug is silent. */
                debug(DBG_FAR1, "prev=%s name=%s flags %d",
                      lval->symbol ? lval->symbol->name : "",
                      ptr ? ptr->name : "",
                      lval->flags);
                flags = member_type->flags;

                if ( is_far_address(lval->node) )
                    flags |= FARACC;
                lval->flags = flags;
                lval->node = ast_binop(OP_ADD, lval->node, ast_literal(type_int,member_type->offset));
                lval->offset = member_type->offset;
                lval->symbol = NULL;
                lval->ltype = parent_const || parent_volatile
                            ? qualify_member(member_type, parent_const, parent_volatile) : member_type;
                lval->indirect_kind = lval->val_type = member_type->kind;
                lval->ptr_type = lval->is_const = lval->const_val = 0;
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
postfix_done:
    if (ptr && ptr->ctype->kind == KIND_FUNC) {
        lval->symbol = NULL;  // TODO: Can we actually set it correctly here? - Needed for verification of func ptr arguments
        lval->ltype = ptr->ctype;
        lval->flags = ptr->flags;
        return 0;
    } else if ( ptr && ptr->ctype->flags & FARACC ) {
        lval->flags = FARACC;
    }
    return k;
}
