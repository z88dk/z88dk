/*
 *      sccz80 — AST optimization passes
 *
 *  Self-contained tree-rewrite passes that run between AST construction
 *  and any consumer (the IR builder).
 *
 *  Implemented passes (run in this order from ast_opt_run()):
 *    1. ast_fold_constants — replaces binary/unary operators over
 *       literal-only operands with a single AST_LITERAL.
 *    2. ast_simplify_algebraic — identity reductions: x+0 → x,
 *       x*1 → x, x*0 → 0, x-x → 0, etc. Runs after fold so e.g.
 *       (x+1)+0 first folds to (x+1) before the +0 identity fires.
 *    3. ast_dead_code — drops unreachable branches of `if (0)` /
 *       `if (1)`, ternary with constant cond, statements after an
 *       unconditional AST_JUMP / AST_RETURN within a compound.
 *       A label inside a later statement keeps that statement.
 *
 *  Each pass mutates the tree in place. Replaced sub-trees are leaked
 *  (acceptable for compilation lifetime). Side-effecting ops
 *  (assignments, pre/post-step) are never folded or rewritten away.
 */

#include "ccdefs.h"
#include "define.h"

extern Node *ast_literal(Type *type, zdouble value);
extern Node *ast_literal_int(Type *type, uint64_t value);

/* ----- Generic child traversal ---------------------------------------
   The per-variant Node child layout lives in ast_for_each_child only. Passes
   recurse through it rather than enumerating fields per ast_type, and mutating
   passes write back through ast_slot_set so direct fields and array elements
   are handled alike. A new AST variant needs one case in the switch. */

/* A "slot" is the address of a Node* — either a named field of a
   parent node, or a position inside an array-valued field. The
   slot pointer is valid only for the duration of the callback. */
typedef struct {
    Node **direct;   /* != NULL: address of a Node* field */
    array *arr;     /* != NULL: array; arr_idx is the position */
    int    arr_idx;
} AstSlot;

static inline Node *ast_slot_get(const AstSlot *s)
{
    return s->direct ? *s->direct
                     : (Node *)array_get_byindex(s->arr, s->arr_idx);
}

static inline void ast_slot_set(const AstSlot *s, Node *n)
{
    if (s->direct) *s->direct = n;
    else           array_set_byindex(s->arr, s->arr_idx, n);
}

typedef void (*ast_visit_fn)(const AstSlot *slot, void *ctx);

/* Call `fn` once per child of `parent`; NULL parent is a no-op. The slot is
   valid only for the duration of the callback. */
static void ast_for_each_child(Node *parent, ast_visit_fn fn, void *ctx)
{
    if (!parent) return;
    AstSlot s = {0};
#define SLOT(F) do {                                                    \
        s.direct = &parent->F; s.arr = NULL;                            \
        fn(&s, ctx);                                                    \
    } while (0)
#define EACH(F) do {                                                    \
        if (parent->F) {                                                \
            s.direct = NULL; s.arr = parent->F;                         \
            int _n = array_len(parent->F);                              \
            for (s.arr_idx = 0; s.arr_idx < _n; s.arr_idx++)            \
                fn(&s, ctx);                                            \
        }                                                               \
    } while (0)

    switch (parent->ast_type) {
    /* Leaves. The union slot in these variants holds a non-pointer
       (zval, sym, label) so blindly reading node->left etc. would
       interpret those bits as a Node*. */
    case AST_LITERAL:
    case AST_STR_LIT:
    case AST_LOCAL_VAR:
    case AST_GLOBAL_VAR:
    case AST_LABEL:
    case AST_JUMP:
    case AST_UNDECL:
    case AST_INIT_STATIC:
    case AST_ASM:
    case AST_PREBUILT:
        break;

    /* Binary operators incl. compound assignments. */
    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV: case OP_MOD:
    case OP_AND: case OP_OR:  case OP_XOR:
    case OP_EQ:  case OP_NE:
    case OP_LT:  case OP_LE: case OP_GT: case OP_GE:
    case OP_SSHR: case OP_SSHL: case OP_USHR: case OP_USHL:
    case OP_OROR: case OP_ANDAND:
    case OP_ASSIGN:
    case OP_AADD: case OP_ASUB: case OP_AMULT:
    case OP_ADIV: case OP_AMOD:
    case OP_AAND: case OP_AOR: case OP_AXOR:
    case OP_ASSHL: case OP_ASSHR:
        SLOT(left);
        SLOT(right);
        break;

    /* Unary operators — pre/post step, deref, addr, cast, sizeof,
       arithmetic neg / comp / lneg, plus AST_DEREF / AST_ADDR (the
       parser-side "address marker" wrappers). */
    case OP_NEG: case OP_COMP: case OP_LNEG:
    case OP_DEREF: case OP_ADDR:
    case AST_DEREF: case AST_ADDR:
    case OP_PRE_INC: case OP_POST_INC:
    case OP_PRE_DEC: case OP_POST_DEC:
    case OP_CAST:
    case OP_SIZEOF:
        SLOT(operand);
        break;

    case AST_FUNC_CALL:
    case AST_FUNCPTR_CALL:
        EACH(args);
        SLOT(callee);
        break;

    case AST_RETURN:
        SLOT(retval);
        break;

    case AST_COMPOUND_STMT:
    case AST_INIT_LIST:
        EACH(stmts);
        break;

    case AST_IF:
    case AST_TERNARY:
        SLOT(cond);
        SLOT(then);
        SLOT(els);
        break;

    case AST_SWITCH:
        SLOT(sw_expr);
        SLOT(sw_body);
        /* sw_cases holds the dispatch-table AST_SWITCH_CASE nodes,
           distinct from the AST_LABEL markers that docase() inserts
           into sw_body. The two arrays don't share nodes, so we need
           to walk both — passes like jump-threading reach the case
           dispatches only through here. */
        EACH(sw_cases);
        break;

    case AST_SWITCH_CASE:
        SLOT(sw_value);
        break;

    case AST_DECL:
        SLOT(declvar);
        break;

    case AST_CRITICAL:
        SLOT(operand);
        break;

    case AST_LOOP_COUNTDOWN:
        SLOT(loop_init);
        SLOT(loop_body);
        break;

    case AST_PRESERVE_BC:
        SLOT(operand);
        break;
    }

#undef SLOT
#undef EACH
}

/* ----- Type normalisation --------------------------------------------
   Gives every expression node its C result type before the passes below. */

/* C §6.3.1.8 "usual arithmetic conversions" — picks the result type
   for a binop on two integer types after integer promotions. Three
   sub-rules:
     1. Same rank: if either operand is unsigned, result is unsigned.
     2. Higher-ranked operand is unsigned: result is that operand.
     3. Higher-ranked operand is signed: if it can represent all
        values of the smaller (size_bytes > smaller.size_bytes since
        z80 widths are 1/2/4/8 — strictly greater means the signed
        range covers the unsigned), result is the signed higher.
        Otherwise return the unsigned variant of the higher rank.
   For sccz80's z80 size table (int 2B, long 4B, longlong 8B) the
   "otherwise" branch never fires — each rank's signed type strictly
   wider in bytes than the smaller's unsigned — but keep it for safety. */
static Type *promote_integer_pair(Type *t1, Type *t2,
                                  Type *signed_same, Type *unsigned_same,
                                  Kind same_kind)
{
    /* Same rank case. */
    int t1_same = (t1->kind == same_kind);
    int t2_same = (t2->kind == same_kind);
    if (t1_same && t2_same)
        return (t1->isunsigned || t2->isunsigned) ? unsigned_same : signed_same;
    /* Cross-rank: the operand with `same_kind` is the higher rank. */
    Type *higher  = t1_same ? t1 : t2;
    Type *smaller = t1_same ? t2 : t1;
    if (higher->isunsigned) return higher;
    /* Higher signed; can it represent the smaller unsigned? Yes iff
       its size is strictly greater (z80's doubling-rank size table). */
    if (smaller->isunsigned && higher->size <= smaller->size)
        return unsigned_same;
    return higher;
}

static Type *promote_types(Type *t1, Type *t2)
{
    if (!t1) return t2;
    if (!t2) return t1;
    /* Pointer arithmetic preserves the pointer-ness: (ptr + int) is
       still a pointer address. Without this, OP_ADD demotes a pointer
       expression to a plain int — affecting downstream type
       inspection (e.g. ast_typecheck's pointer-vs-non-pointer check
       on a comparison like `p == &arr[5]`) and far-pointer codegen
       which needs to see KIND_CPTR through the arithmetic. */
    if (t1->kind == KIND_CPTR)                                  return t1;
    if (t2->kind == KIND_CPTR)                                  return t2;
    if (t1->kind == KIND_PTR || t1->kind == KIND_ARRAY)         return t1;
    if (t2->kind == KIND_PTR || t2->kind == KIND_ARRAY)         return t2;
    if (t1->kind == KIND_DOUBLE   || t2->kind == KIND_DOUBLE)   return type_double;
    if (t1->kind == KIND_FLOAT16  || t2->kind == KIND_FLOAT16)  return type_float16;
    if (t1->kind == KIND_ACCUM32  || t2->kind == KIND_ACCUM32)  return type_accum32;
    if (t1->kind == KIND_ACCUM16  || t2->kind == KIND_ACCUM16)  return type_accum16;
    if (t1->kind == KIND_LONGLONG || t2->kind == KIND_LONGLONG)
        return promote_integer_pair(t1, t2, type_longlong, type_ulonglong, KIND_LONGLONG);
    if (t1->kind == KIND_LONG || t2->kind == KIND_LONG)
        return promote_integer_pair(t1, t2, type_long, type_ulong, KIND_LONG);
    if (t1->kind == KIND_INT || t2->kind == KIND_INT)
        return promote_integer_pair(t1, t2, type_int, type_uint, KIND_INT);
    return type_int;
}

/* Integer promotions. unsigned char fits in signed int, so a char
   promotes to signed int. short is the same width as int. */
static Type *integer_promote_type(const Type *t)
{
    if (!t || !kind_is_integer(t->kind))
        return t ? (Type *)t : type_int;
    if (t->kind == KIND_CHAR)
        return type_int;
    if ((t->kind == KIND_SHORT || t->kind == KIND_INT) && t->isunsigned)
        return type_uint;
    if (t->kind == KIND_SHORT || t->kind == KIND_INT)
        return type_int;
    if (t->kind == KIND_LONG)
        return t->isunsigned ? type_ulong : type_long;
    if (t->kind == KIND_LONGLONG)
        return t->isunsigned ? type_ulonglong : type_longlong;
    return type_int;
}

/* True for a tree made only of double literals and arithmetic/negation of
   them, i.e. something ast_fold_constants will collapse to one double
   literal. */
static int is_double_const_tree(Node *n)
{
    if (!n || !n->type || n->type->kind != KIND_DOUBLE) return 0;
    switch (n->ast_type) {
    case AST_LITERAL: return 1;
    case OP_NEG:      return is_double_const_tree(n->operand);
    case OP_MULT: case OP_DIV: case OP_ADD: case OP_SUB:
        return is_double_const_tree(n->left) && is_double_const_tree(n->right);
    default:          return 0;
    }
}

static void retype_const_tree_f16(Node *n)
{
    n->type = type_float16;
    if (n->ast_type == OP_NEG) retype_const_tree_f16(n->operand);
    else if (n->ast_type != AST_LITERAL) {
        retype_const_tree_f16(n->left);
        retype_const_tree_f16(n->right);
    }
}

/* `_Float16 OP <double constant>`: keep the constant in _Float16 (as sccz80
   does) rather than promoting to double. Strict C would promote, but the
   double tier (math48) is not linked under --math16, and the result is
   stored back to _Float16 anyway. */
static void narrow_double_const_vs_f16(Node *l, Node *r)
{
    if (!l || !r || !l->type || !r->type) return;
    if (l->type->kind == KIND_FLOAT16 && is_double_const_tree(r))
        retype_const_tree_f16(r);
    else if (r->type->kind == KIND_FLOAT16 && is_double_const_tree(l))
        retype_const_tree_f16(l);
}

/* An arm of ?: that needs a library conversion to the type of the result */
static Node *ternary_arm(Node *arm, Type *type)
{
    if (!arm || !arm->type || !type || arm->type->kind == type->kind
        || !(kind_is_decimal(type->kind) || type->kind == KIND_LONGLONG)
        || !(kind_is_decimal(arm->type->kind) || kind_is_integer(arm->type->kind)))
        return arm;
    return ast_cast(type, arm);
}

void ast_normalize_types(Node *node)
{
    if (!node) return;
    switch (node->ast_type) {
    case AST_LITERAL:
    case AST_STR_LIT:
    case AST_LOCAL_VAR:
    case AST_GLOBAL_VAR:
        break;
    case AST_FUNC_CALL:
        for (int i = 0; i < array_len(node->args); i++)
            ast_normalize_types(array_get_byindex(node->args, i));
        /* A direct call carries a callee expression too when the parser
           demoted it to a pointer call (expr.c, ptr == NULL). */
        ast_normalize_types(node->callee);
        /* Unwrap node->type from `KIND_FUNC` to the function's
           return type. The parser stamps the call node with the
           function's full type at construction; without unwrapping
           here, downstream type inspection (the cast lowering in particular)
           sees KIND_FUNC and skips the type conversion — e.g. a
           `_Accum` return from `(int)foo()` would emit no
           `l_fix16_f2sint`. The call lowering reads the function's own
           type from node->fntype. */
        if (node->type && node->type->kind == KIND_FUNC
            && node->type->return_type) {
            node->type = node->type->return_type;
        }
        break;
    case AST_FUNCPTR_CALL:
        for (int i = 0; i < array_len(node->args); i++)
            ast_normalize_types(array_get_byindex(node->args, i));
        /* The callee expression is a child as well, and for `tab[i](x)` it is
           where the index arithmetic lives. Skipping it left node->type NULL
           through that whole subtree, so every pass that consults a type
           declined to act: `tab[i]` kept an l_mult for the 2-byte stride that
           the identical `itab[i]` reduces to `add hl,hl`. */
        ast_normalize_types(node->callee);
        if (node->type && node->type->kind == KIND_FUNC
            && node->type->return_type)
            node->type = node->type->return_type;
        break;
    case OP_USHR: case OP_USHL: case OP_SSHR: case OP_SSHL:
        /* Shifts don't apply the usual arithmetic conversions —
           C §6.5.7: result type is the LHS type (after integer
           promotion for narrower-than-int operands). Lumping these
           with arith ops via promote_types caused `unsigned long
           >> 1` to land as plain `long`, dropping the unsignedness
           that the shift lowering reads to choose `srl d` vs
           `sra d` — meaning the unsigned-correct logical shift
           never fired. */
        ast_normalize_types(node->left);
        ast_normalize_types(node->right);
        if (node->left && node->left->type) {
            Kind lk = node->left->type->kind;
            if (lk == KIND_CHAR) node->type = type_int;  /* int-promotion */
            else                 node->type = node->left->type;
        }
        break;
    case OP_MULT: case OP_DIV: case OP_MOD: case OP_ADD: case OP_SUB:
    case OP_OR: case OP_AND: case OP_XOR:
        ast_normalize_types(node->left);
        ast_normalize_types(node->right);
        if (node->ast_type == OP_MULT || node->ast_type == OP_DIV
            || node->ast_type == OP_ADD || node->ast_type == OP_SUB)
            narrow_double_const_vs_f16(node->left, node->right);
        node->type = promote_types(node->left->type, node->right->type);
        /* `ptr - ptr` is the one case where promote_types over-counts:
           C semantics say the result is ptrdiff_t (integer), not a
           pointer. Override here so downstream type inspection
           (ast_typecheck, comparison result type, etc.) sees an int. */
        if (node->ast_type == OP_SUB
            && node->left->type && node->right->type
            && (node->left->type->kind == KIND_PTR
                || node->left->type->kind == KIND_CPTR
                || node->left->type->kind == KIND_ARRAY)
            && (node->right->type->kind == KIND_PTR
                || node->right->type->kind == KIND_CPTR
                || node->right->type->kind == KIND_ARRAY)) {
            node->type = type_int;
        }
        break;
    case OP_EQ: case OP_NE: case OP_GT: case OP_GE: case OP_LT: case OP_LE:
    case OP_OROR: case OP_ANDAND:
        /* Comparisons / logical ops yield `int` regardless of operand
           promotion. Operand types still need normalising for the
           signedness-aware lowering. */
        ast_normalize_types(node->left);
        ast_normalize_types(node->right);
        if (node->ast_type != OP_OROR && node->ast_type != OP_ANDAND)
            narrow_double_const_vs_f16(node->left, node->right);
        if (!node->type) node->type = type_int;
        break;
    case OP_PRE_INC: case OP_POST_INC: case OP_PRE_DEC: case OP_POST_DEC:
        ast_normalize_types(node->operand);
        if (!node->type) node->type = node->operand->type;
        break;
    case OP_LNEG:
        ast_normalize_types(node->operand);
        if (!node->type) node->type = type_int;
        break;
    case OP_COMP: case OP_NEG:
        /* ~ and unary minus promote first. `(long)~(unsigned char)0`
           is -1. `-(unsigned char)200` is -200. */
        ast_normalize_types(node->operand);
        if (!node->type)
            node->type = integer_promote_type(node->operand ? node->operand->type : NULL);
        break;
    case OP_DEREF:
        /* Preserve the storage type the parser stamped on the load
           — don't overwrite. */
        ast_normalize_types(node->operand);
        if (!node->type) node->type = node->operand->type;
        break;
    case OP_ADDR:
        /* &x has type `pointer to operand-type`. The parser wraps
           with OP_ADDR but leaves node->type unset (it tracks the
           pointee type on the LVALUE struct separately), so we
           reconstruct it here. Without this, downstream consumers
           (variadic arg-size calculation, the call push-
           width dispatch, ast_typecheck) see `&long_local` as
           `long` and push 4 bytes instead of 2. */
        ast_normalize_types(node->operand);
        if (!node->type) {
            Type *pointee = node->operand ? node->operand->type : NULL;
            node->type = pointee ? make_pointer(pointee) : type_int;
        }
        break;
    case OP_ASSIGN: case OP_AADD: case OP_ASUB:
    case OP_AMULT: case OP_ADIV: case OP_AMOD:
    case OP_AAND: case OP_AOR: case OP_AXOR:
    case OP_ASSHL: case OP_ASSHR:
        ast_normalize_types(node->left);
        ast_normalize_types(node->right);
        if (!node->type) node->type = node->left->type;
        break;
    case OP_CAST:
        ast_normalize_types(node->operand);
        /* node->type is set by the parser to the cast target. */
        break;
    case AST_TERNARY:
        ast_normalize_types(node->cond);
        if (node->then) ast_normalize_types(node->then);
        if (node->els)  ast_normalize_types(node->els);
        if (!node->type && node->then && node->els)
            node->type = promote_types(node->then->type, node->els->type);
        node->then = ternary_arm(node->then, node->type);
        node->els  = ternary_arm(node->els, node->type);
        break;
    case AST_RETURN:
        ast_normalize_types(node->retval);
        node->type = node->retval ? node->retval->type : type_void;
        break;
    case AST_COMPOUND_STMT:
        for (int i = 0; i < array_len(node->stmts); i++)
            ast_normalize_types(array_get_byindex(node->stmts, i));
        break;
    case AST_IF:
        ast_normalize_types(node->cond);
        ast_normalize_types(node->then);
        if (node->els) ast_normalize_types(node->els);
        break;
    case AST_SWITCH:
        ast_normalize_types(node->sw_expr);
        if (node->sw_body) ast_normalize_types(node->sw_body);
        break;
    case AST_SWITCH_CASE:
        ast_normalize_types(node->sw_value);
        break;
    case AST_CRITICAL:
        ast_normalize_types(node->operand);
        break;
    case AST_LABEL:
    case AST_JUMP:
    case AST_UNDECL:
    case AST_ASM:
    case AST_PREBUILT:
        break;
    case AST_DECL:
        if (node->declvar) ast_normalize_types(node->declvar);
        break;
    default:
        break;
    }
}

static int try_fold_unop(int kind, int64_t v, int64_t *out)
{
    switch (kind) {
    case OP_NEG:  *out = (int64_t)(0ull - (uint64_t)v); return 1;
    case OP_COMP: *out = ~v;       return 1;
    case OP_LNEG: *out = (v == 0); return 1;
    }
    return 0;
}

/* INT64_MIN / -1 does not fit in a signed 64-bit result. The host
   divide traps on x86. Signed overflow wraps: the quotient is the
   minimum and the remainder is 0. */
static int64_t signed_div_mod(int is_mod, int64_t left, int64_t right)
{
    if (left == INT64_MIN && right == -1)
        return is_mod ? 0 : INT64_MIN;
    if (is_mod)
        return left % right;
    return left / right;
}

static int try_fold_binop(int kind, int64_t l, int64_t r, int64_t *out)
{
    uint64_t ul, ur;

    switch (kind) {
    /* Signed overflow wraps. Add, subtract and multiply use the
       uint64 bit pattern and cast back, the same as an unsigned
       common type. Every width arrives here already converted. */
    case OP_ADD:  ul = (uint64_t)l; ur = (uint64_t)r; *out = (int64_t)(ul + ur); return 1;
    case OP_SUB:  ul = (uint64_t)l; ur = (uint64_t)r; *out = (int64_t)(ul - ur); return 1;
    case OP_MULT: ul = (uint64_t)l; ur = (uint64_t)r; *out = (int64_t)(ul * ur); return 1;
    case OP_DIV:  if (r == 0) return 0; *out = signed_div_mod(0, l, r); return 1;
    /* Signed `/` and `%` fold with C99 semantics (truncate toward zero;
       remainder takes the dividend's sign, -1 % 2 == -1), matching the runtime
       l_div / l_long_mod helpers and sdcc. */
    case OP_MOD:  if (r == 0) return 0; *out = signed_div_mod(1, l, r); return 1;
    case OP_AND:  *out = l & r; return 1;
    case OP_OR:   *out = l | r; return 1;
    case OP_XOR:  *out = l ^ r; return 1;
    case OP_EQ:   *out = (l == r); return 1;
    case OP_NE:   *out = (l != r); return 1;
    case OP_LT:   *out = (l <  r); return 1;
    case OP_LE:   *out = (l <= r); return 1;
    case OP_GT:   *out = (l >  r); return 1;
    case OP_GE:   *out = (l >= r); return 1;
    case OP_SSHR:
    case OP_USHR:
    case OP_SSHL:
    case OP_USHL:
        /* A negative count, or one past the host width, is not a shift
           this function can perform. The caller folds an out-of-range
           count to zero when it knows the operand width. */
        if (r < 0 || r >= 64)
            return 0;
        if (kind == OP_SSHR) {
            *out = l >> r;                              /* arithmetic */
            return 1;
        }
        if (kind == OP_USHR) {
            /* Logical: a 64-bit value with bit 63 set zero-fills. */
            *out = (int64_t)((uint64_t)l >> r);
            return 1;
        }
        /* Shift the bit pattern. A signed `<<` into bit 63 is UB in C. */
        *out = (int64_t)((uint64_t)l << r);
        return 1;
    case OP_OROR:   *out = (l || r); return 1;
    case OP_ANDAND: *out = (l && r); return 1;
    }
    return 0;
}

/* `l` and `r` are already converted to the common type. Unsigned `/` and
   `%` are not the low bits of a signed division (`-1 / 2u` is 32767), so an
   unsigned common type operates on the uint64 values. */
static int fold_converted_binop(int kind, int64_t l, int64_t r, int is_unsigned,
                                int64_t *out)
{
    if (!is_unsigned)
        return try_fold_binop(kind, l, r, out);

    uint64_t ul = (uint64_t)l;
    uint64_t ur = (uint64_t)r;
    uint64_t uq;
    if ((kind == OP_DIV || kind == OP_MOD) && ur == 0)
        return 0;
    switch (kind) {
    case OP_ADD:  uq = ul + ur; break;
    case OP_SUB:  uq = ul - ur; break;
    case OP_MULT: uq = ul * ur; break;
    case OP_DIV:  uq = ul / ur; break;
    case OP_MOD:  uq = ul % ur; break;
    case OP_AND:  uq = ul & ur; break;
    case OP_OR:   uq = ul | ur; break;
    case OP_XOR:  uq = ul ^ ur; break;
    default: return 0;
    }
    *out = (int64_t)uq;
    return 1;
}

/* Decimal counterpart for floating / fixed-point literal-pair fold.
   Only the arithmetic and comparison operators apply — modular and
   bitwise ops aren't defined for non-integer operands and bail.
   Comparisons return 0/1 as zdouble; the caller's result type is
   already int so subsequent integer fold handles it. */
static int is_compare_op(int kind)
{
    return kind == OP_EQ || kind == OP_NE || kind == OP_LT
        || kind == OP_LE || kind == OP_GT || kind == OP_GE;
}

/* Promoted integer width (bits) and signedness of a fold operand's type,
   per C's integer promotions: char (and anything narrower than int) promotes
   to signed int — a 16-bit signed int represents every 8-bit value, so even
   unsigned char becomes signed. short/int stay 16-bit (z88dk short == int);
   a near pointer is an unsigned 16-bit address; a long and a far pointer
   are 32-bit; long long is 64-bit. Null type → signed int. */
static void fold_promoted_int_type(const Type *t, int *width, int *is_unsigned)
{
    Kind k = t ? t->kind : KIND_INT;
    if (k == KIND_LONGLONG)       { *width = 64; *is_unsigned = t->isunsigned; }
    else if (k == KIND_LONG || k == KIND_CPTR)
                                  { *width = 32; *is_unsigned = t ? t->isunsigned : 0; }
    else if (k == KIND_PTR)       { *width = 16; *is_unsigned = 1; }
    else if ((k == KIND_INT || k == KIND_SHORT) && t && t->isunsigned)
                                  { *width = 16; *is_unsigned = 1; }
    else                          { *width = 16; *is_unsigned = 0; }
}

/* Sign-extend the low `width` bits of v into a full int64_t. */
static int64_t fold_sext(int64_t v, int width)
{
    if (width >= 64) return v;
    int sh = 64 - width;
    return (int64_t)((uint64_t)v << sh) >> sh;
}

static int fold_type_width(const Type *t)
{
    Kind k = t ? t->kind : KIND_INT;
    if (k == KIND_CHAR) return 8;
    /* Near pointer is 16 bits. Far pointer keeps the 32-bit register width. */
    if (k == KIND_LONG || k == KIND_CPTR) return 32;
    if (k == KIND_LONGLONG) return 64;
    return 16;
}

static int64_t fold_low_bits(int64_t raw, int width)
{
    if (width >= 64) return raw;
    return (int64_t)((uint64_t)raw & (((uint64_t)1 << width) - 1));
}

/* Signed operand: sign-extend. Unsigned operand: low bits.
   `1L + (3 - 5)` is -1. `65536 - (16384 * 2)` is 98304. */
static int64_t fold_signed_bits(const Node *n)
{
    int64_t raw;
    int width;

    if (!n) return 0;
    raw = node_int_value(n);
    width = fold_type_width(n->type);
    if (n->type && n->type->isunsigned)
        return fold_low_bits(raw, width);
    return fold_sext(raw, width);
}

static int64_t fold_integer_result(int64_t value, const Type *type)
{
    int width;
    int is_unsigned;
    uint64_t mask;

    /* Far pointer: 24 value bits in a 32-bit register. D is padding. */
    if (type && type->kind == KIND_CPTR)
        return (int64_t)((uint32_t)value & 0xffffffu);
    if (!type || !kind_is_integer(type->kind)) return value;
    if (type->kind == KIND_CHAR) width = 8;
    else if (type->kind == KIND_INT || type->kind == KIND_SHORT) width = 16;
    else if (type->kind == KIND_LONG) width = 32;
    else width = 64;
    is_unsigned = type->isunsigned;
    if (width >= 64) return value;
    mask = ((uint64_t)1 << width) - 1;
    if (is_unsigned)
        return (int64_t)((uint64_t)value & mask);
    /* Two's complement wrap, stored sign-extended. `16384 * 2` is
       -32768, so a later widen sign-extends. */
    return fold_sext(value, width);
}

/* A shift's result is the promoted left operand. The count is not part of
   the usual arithmetic conversions, so `>> 1u` of a signed value stays
   signed. Parse-time fold runs before node->type is stamped. */
static Type *fold_shift_type(const Type *stamped, const Type *left)
{
    /* A far pointer shifts in the 32-bit register. The result is not
       type_int: that mask keeps only the low 16 bits. The value itself
       is then reduced to 24 bits. */
    if (left && left->kind == KIND_CPTR)
        return type_ulong;
    if (stamped && kind_is_integer(stamped->kind) && stamped->kind != KIND_CHAR)
        return (Type *)stamped;
    if (left && left->kind == KIND_CHAR)
        return type_int;
    if (left && kind_is_integer(left->kind))
        return (Type *)left;
    return type_int;
}

/* `value` is the operand's own-width mathematical value. Reinterpret it in
   the common type: unsigned keeps the low bits (`-1` to unsigned int is
   65535), signed sign-extends. */
static int64_t fold_as_common(int64_t value, int width, int is_unsigned)
{
    if (is_unsigned)
        return fold_low_bits(value, width);
    return fold_sext(value, width);
}

/* The parser can hand ast_fold_constants a binary node before the type
   normalisation pass has stamped node->type. Derive the usual arithmetic
   conversion type from the literal operands in that case; falling back to
   the left operand would incorrectly fold `3 * 0x2aaaaaab` as a 16-bit int
   when the common type is a 32-bit long. */
static Type *fold_common_integer_type(const Type *a, const Type *b)
{
    int wa, ua, wb, ub;
    fold_promoted_int_type(a, &wa, &ua);
    fold_promoted_int_type(b, &wb, &ub);
    int width, uns;
    if (wa == wb) {
        width = wa;
        uns = ua || ub;
    } else if (wa > wb) {
        width = wa;
        uns = ua;
    } else {
        width = wb;
        uns = ub;
    }
    if (width >= 64) return uns ? type_ulonglong : type_longlong;
    if (width >= 32) return uns ? type_ulong : type_long;
    return uns ? type_uint : type_int;
}

/* Fold an integer comparison honouring C's usual arithmetic conversions:
   normalise both operands to their common type's width and signedness before
   comparing. Without this the operands are compared as raw signed int64, so
   e.g. (int)0x8000 == (unsigned)0x8000 folds false (-32768 vs 32768) instead
   of true (both 0x8000 as unsigned int). */
static int try_fold_compare(int kind, int64_t l, int64_t r,
                            const Type *lt, const Type *rt, int64_t *out)
{
    int wl, ul, wr, ur;
    fold_promoted_int_type(lt, &wl, &ul);
    fold_promoted_int_type(rt, &wr, &ur);
    int cw, cu;
    if (wl == wr)      { cw = wl;          cu = ul || ur; }
    else if (wl > wr)  { cw = wl;          cu = ul; }
    else               { cw = wr;          cu = ur; }

    if (cu) {
        uint64_t mask = (cw >= 64) ? ~(uint64_t)0 : (((uint64_t)1 << cw) - 1);
        uint64_t a = (uint64_t)l & mask, b = (uint64_t)r & mask;
        switch (kind) {
        case OP_EQ: *out = (a == b); return 1;
        case OP_NE: *out = (a != b); return 1;
        case OP_LT: *out = (a <  b); return 1;
        case OP_LE: *out = (a <= b); return 1;
        case OP_GT: *out = (a >  b); return 1;
        case OP_GE: *out = (a >= b); return 1;
        }
    } else {
        int64_t a = fold_sext(l, cw), b = fold_sext(r, cw);
        switch (kind) {
        case OP_EQ: *out = (a == b); return 1;
        case OP_NE: *out = (a != b); return 1;
        case OP_LT: *out = (a <  b); return 1;
        case OP_LE: *out = (a <= b); return 1;
        case OP_GT: *out = (a >  b); return 1;
        case OP_GE: *out = (a >= b); return 1;
        }
    }
    return 0;
}

static int try_fold_binop_decimal(int kind, zdouble l, zdouble r, zdouble *out)
{
    switch (kind) {
    case OP_ADD:  *out = l + r; return 1;
    case OP_SUB:  *out = l - r; return 1;
    case OP_MULT: *out = l * r; return 1;
    case OP_DIV:  if (r == 0) return 0; *out = l / r; return 1;
    case OP_EQ:   *out = (zdouble)(l == r); return 1;
    case OP_NE:   *out = (zdouble)(l != r); return 1;
    case OP_LT:   *out = (zdouble)(l <  r); return 1;
    case OP_LE:   *out = (zdouble)(l <= r); return 1;
    case OP_GT:   *out = (zdouble)(l >  r); return 1;
    case OP_GE:   *out = (zdouble)(l >= r); return 1;
    }
    return 0;
}

/* Evaluate an all-constant decimal expression without routing integer leaves
   through zdouble.  zdouble is deliberately configurable for host-precision
   testing and may be only binary32; using it for a 32-bit integer before a
   later cancellation can therefore change the value (305419896 becomes
   305419904).  Keep the intermediate in long double and only materialise the
   result as zdouble when that final result is representable there. */
static int eval_decimal_exact(Node *node, long double *out)
{
    long double l, r;

    if (!node) return 0;
    if (node->ast_type == AST_LITERAL) {
        if (!node->type) return 0;
        if (kind_is_integer(node->type->kind)) {
            *out = node->type->isunsigned
                 ? (long double)node_int_bits(node)
                 : (long double)fold_sext(node_int_value(node),
                                          fold_type_width(node->type));
            return 1;
        }
        if (kind_is_decimal(node->type->kind)) {
            *out = (long double)node->zval;
            return 1;
        }
        return 0;
    }
    if (node->ast_type == OP_NEG) {
        return eval_decimal_exact(node->operand, out) ? (*out = -*out, 1) : 0;
    }
    switch (node->ast_type) {
    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV:
    case OP_EQ: case OP_NE: case OP_LT: case OP_LE:
    case OP_GT: case OP_GE:
        break;
    default:
        return 0;
    }
    if (!eval_decimal_exact(node->left, &l)
        || !eval_decimal_exact(node->right, &r))
        return 0;

    switch (node->ast_type) {
    case OP_ADD:  *out = l + r; return 1;
    case OP_SUB:  *out = l - r; return 1;
    case OP_MULT: *out = l * r; return 1;
    case OP_DIV:  if (r == 0) return 0; *out = l / r; return 1;
    case OP_EQ:   *out = (l == r); return 1;
    case OP_NE:   *out = (l != r); return 1;
    case OP_LT:   *out = (l <  r); return 1;
    case OP_LE:   *out = (l <= r); return 1;
    case OP_GT:   *out = (l >  r); return 1;
    case OP_GE:   *out = (l >= r); return 1;
    default:      return 0;
    }
}

static int contains_decimal_literal(Node *node)
{
    if (!node) return 0;
    if (node->ast_type == AST_LITERAL)
        return node->type && kind_is_decimal(node->type->kind);
    if (node->ast_type == OP_NEG)
        return contains_decimal_literal(node->operand);
    switch (node->ast_type) {
    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV:
    case OP_EQ: case OP_NE: case OP_LT: case OP_LE:
    case OP_GT: case OP_GE:
        return contains_decimal_literal(node->left)
            || contains_decimal_literal(node->right);
    default:
        return 0;
    }
}

int ast_eval_decimal_exact(Node *node, long double *out)
{
    if (!contains_decimal_literal(node)) return 0;
    return eval_decimal_exact(node, out);
}

/* Decimal folding may only consume an integer literal through zdouble when
   that conversion is lossless.  Otherwise leave the mixed expression for
   lowering: the integer literal retains its exact bits until it is converted
   to the target floating representation. */
static int integer_literal_fits_zdouble(const Node *node)
{
    if (!node || !node->int_literal || !node->type
        || !kind_is_integer(node->type->kind))
        return 1;

    if (node->type->isunsigned) {
        uint64_t value = node_int_bits(node);
        if (value > (uint64_t)INT64_MAX)
            return 0;
        return (uint64_t)(int64_t)(zdouble)value == value;
    }

    int64_t value = node_int_value(node);
    return (int64_t)(zdouble)value == value;
}

/*
 * Recursive fold. Returns the (possibly replaced) node. Caller assigns
 * the return back to the original slot.
 *
 * Post-order: recurse children first via the generic iterator, then
 * apply the local rewrite (literal-on-literal fold, cast narrowing,
 * div/0 + over-width-shift warnings) on the now-folded children.
 */
/* Defined with the dead-code pass below; the ternary fold needs it. */
static int literal_truthy(Node *n);
static int cse_type_bits(const Type *t);

/* Magnitude within 24 bits. Unsigned, so the high bit does not negate.
   A signed absolute value of that bit is undefined, and the wrapped
   result is still negative, so it would pass a signed compare. */
static int magnitude_fits_24(const Node *n)
{
    uint64_t v = (uint64_t)node_int_value(n);

    return v <= (uint64_t)(1 << 24) || (uint64_t)-v <= (uint64_t)(1 << 24);
}

static Node *fold_int_literal(Node *at, Type *type, uint64_t value)
{
    Node *n = ast_literal_int(type ? type : type_int, value);
    if (at) {
        n->filename = at->filename;
        n->line = at->line;
        n->level = at->level;
        n->block = at->block;
    }
    return n;
}

static void fold_visit(const AstSlot *slot, void *ctx)
{
    (void)ctx;
    Node *n = ast_slot_get(slot);
    if (!n) return;
    Node *r = ast_fold_constants(n);
    if (r != n) ast_slot_set(slot, r);
}

Node *ast_fold_constants(Node *node)
{
    if (!node) return NULL;

    ast_for_each_child(node, fold_visit, NULL);

    switch (node->ast_type) {
    /* Unary ops: fold if the operand is a literal (excluding the
       lvalue/address marker ops and the side-effect-laden steps). */
    case OP_NEG: case OP_COMP: case OP_LNEG:
        if (node->operand && node->operand->ast_type == AST_LITERAL) {
            /* Floating literal: fold in the double domain. The integer
               path below casts zval to int64_t, which would truncate the
               fraction (e.g. -2.5 → -2.0). ~ on a float is invalid C —
               leave it for diagnosis. */
            if (node->operand->type
                && kind_is_floating(node->operand->type->kind)) {
                zdouble fv = node->operand->zval;
                Type *t = node->type ? node->type : node->operand->type;
                if (node->ast_type == OP_NEG)
                    return ast_literal(t, -fv);
                if (node->ast_type == OP_LNEG)
                    return ast_literal(type_int, (zdouble)(fv == 0));
                return node;
            }
            int64_t v = (node->ast_type == OP_LNEG)
                      ? node_int_value(node->operand)
                      : fold_signed_bits(node->operand);
            int64_t r;
            if (try_fold_unop(node->ast_type, v, &r)) {
                Type *t;
                if (node->ast_type == OP_LNEG)
                    return fold_int_literal(node, type_int, (uint64_t)r);
                /* constexpr folds before ast_normalize_types, so promote
                   here as well as in the normaliser. */
                t = integer_promote_type(node->operand->type);
                r = fold_integer_result(r, t);
                return fold_int_literal(node, t, (uint64_t)r);
            }
        }
        return node;

    case OP_CAST:
        /* Absorb an integer-literal operand into a literal with the cast
           type. Without this, an OP_ADD whose operands are `(char)200`
           + `(char)100` doesn't fold because the OP_CAST wrappers block
           the literal-literal pattern below. We narrow the value to the
           target width *only* when the cast actually narrows (dst kind
           strictly narrower than src kind) — mirrors docast()'s
           `if (cast_type->kind < val_type)` gate. A `(char)` applied to
           a literal already typed `char` is a no-op for value purposes,
           matching legacy's "char + char fits → int" promotion path. We
           fold integer→integer and integer→pointer casts; the
           latter covers `(T*)0` patterns (e.g. NULL written as
           `((void*)0)`) so they reduce to a literal usable as a
           constant initialiser. A float literal cast to an integer
           folds too (below); other float and fixed-point casts keep
           their OP_CAST so the walker emits the proper conversion
           helper. */
        /* `(int)(double)1.5` */
        if (node->operand && node->operand->ast_type == OP_CAST && node->operand->operand
            && node->type && kind_is_integer(node->type->kind)
            && node->operand->type && node->operand->type->kind == KIND_DOUBLE
            && node->operand->operand->ast_type == AST_LITERAL && node->operand->operand->type
            && (kind_is_floating(node->operand->operand->type->kind)
                ? !node->operand->operand->int_literal
                : kind_is_integer(node->operand->operand->type->kind)
                  && magnitude_fits_24(node->operand->operand)))
            node->operand = node->operand->operand;
        if (node->operand
            && node->operand->ast_type == AST_LITERAL
            && node->type
            && (kind_is_integer(node->type->kind)
                || node->type->kind == KIND_PTR
                || node->type->kind == KIND_CPTR)
            && node->operand->type
            && (kind_is_integer(node->operand->type->kind)
                /* A far pointer cast to an integer keeps 24 value bits.
                   D is padding. A near pointer is not masked here. */
                || (node->operand->type->kind == KIND_CPTR
                    && kind_is_integer(node->type->kind))
                /* A float literal cast to an integer type folds to its
                   truncated value (as sccz80 does), instead of a runtime
                   dload + ifix that needs the double library linked. */
                || (kind_is_floating(node->operand->type->kind)
                    && kind_is_integer(node->type->kind)
                    && !node->operand->int_literal
                    && (double)node->operand->zval > -9.0e18
                    && (double)node->operand->zval <  9.0e18))) {
            int64_t v = node_int_value(node->operand);
            int64_t narrowed = v;
            Kind dst = node->type->kind;
            if (node->operand->type->kind == KIND_CPTR)
                v = narrowed = (int64_t)((uint32_t)v & 0xffffffu);
            /* Reduce the literal to the TARGET type's representable range:
               mask to its width and reinterpret per its signedness. Not
               gated on dst<src — a same-width signedness change is also a
               value change (`(unsigned int)-1` is 65535, not -1; `(int)
               0xffff` is -1) and a widen-to-unsigned reinterprets a
               negative (`(unsigned long)-1` is 0xFFFFFFFF). The range MUST
               track signedness: a sign-agnostic [-128,255]-style range
               leaves `(unsigned char)-7` as -7 and `(signed char)200` as
               200. In-range values mask to themselves (no-op). KIND src
               ordering: CHAR<SHORT<INT<LONG<LONGLONG. */
            if (kind_is_integer(dst)) {
                int is_un = node->type->isunsigned;
                int64_t lo = 0, hi = 0;
                int known = 1;
                if (dst == KIND_CHAR) {
                    lo = is_un ? 0 : -128;       hi = is_un ? 255 : 127;
                } else if (dst == KIND_INT || dst == KIND_SHORT) {
                    lo = is_un ? 0 : -32768;     hi = is_un ? 65535 : 32767;
                } else if (dst == KIND_LONG) {
                    lo = is_un ? 0 : INT32_MIN;  hi = is_un ? UINT32_MAX : INT32_MAX;
                } else {
                    known = 0;   /* LONGLONG: int64 zval already models it */
                }
                if (known && (v < lo || v > hi)) {
                    if (dst == KIND_CHAR) {
                        narrowed = is_un ? (int64_t)(uint8_t)(v & 0xff)
                                         : (int64_t)(int8_t)(v & 0xff);
                    } else if (dst == KIND_INT || dst == KIND_SHORT) {
                        narrowed = is_un ? (int64_t)(uint16_t)(v & 0xffff)
                                         : (int64_t)(int16_t)(v & 0xffff);
                    } else {
                        narrowed = is_un ? (int64_t)(uint32_t)(v & 0xffffffff)
                                         : (int64_t)(int32_t)(v & 0xffffffff);
                    }
                }
            } else if (dst == KIND_CPTR) {
                /* Far pointer value is 24 bits. D is cleared on a load. */
                narrowed = (int64_t)((uint32_t)v & 0xffffffu);
            } else if (dst == KIND_PTR) {
                /* Near pointer value is 16 bits. */
                narrowed = (int64_t)((uint64_t)v & 0xffffu);
            }
            return fold_int_literal(node, node->type, (uint64_t)narrowed);
        }
        /* `(_Float16)<float literal>`: the literal becomes an f16 literal
           (rounded when emitted) rather than dload + l_f48_ftof16, which
           --math16 does not link. */
        if (node->operand && node->operand->ast_type == AST_LITERAL
            && node->type && node->type->kind == KIND_FLOAT16
            && node->operand->type
            && kind_is_floating(node->operand->type->kind)
            && !node->operand->int_literal) {
            node->operand->type = type_float16;
            return node->operand;
        }
        /* A narrowing cast of a value ternary moves into the arms, so each
           arm computes only the bits the cast keeps and the join holds the
           narrow value. */
        if (node->operand && node->operand->ast_type == AST_TERNARY
            && node->operand->cond && node->operand->then && node->operand->els
            && node->type && node->operand->type
            && kind_is_integer(node->type->kind)
            && kind_is_integer(node->operand->type->kind)
            && cse_type_bits(node->type) > 0
            && cse_type_bits(node->type) < cse_type_bits(node->operand->type)) {
            Node *t = node->operand;
            Node *c1 = ast_cast(node->type, t->then);
            Node *c2 = ast_cast(node->type, t->els);
            c1->filename = c2->filename = node->filename;
            c1->line = c2->line = node->line;
            c1->level = c2->level = node->level;
            c1->block = c2->block = node->block;
            t->then = ast_fold_constants(c1);
            t->els  = ast_fold_constants(c2);
            t->type = node->type;
            return t;
        }
        return node;

    /* Binary ops we can fold (16-bit int-class). Side-effecting ops
       (assignments) are never folded. */
    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV: case OP_MOD:
    case OP_AND: case OP_OR:  case OP_XOR:
    case OP_EQ:  case OP_NE:
    case OP_LT:  case OP_LE:  case OP_GT:  case OP_GE:
    case OP_SSHR: case OP_SSHL: case OP_USHR: case OP_USHL:
    case OP_OROR: case OP_ANDAND: {
        Node *L = node->left, *R = node->right;
        /* Div/mod by zero. Fires whenever the RHS is a literal 0
           regardless of whether the LHS is a literal — so this
           catches both `5/0` (folded directly) and `x/0` after
           const-prop turned `x = 0;` into a literal. Result is
           defined as zero to match legacy plnge2a behaviour. */
        /* Compare the LITERAL VALUE, not a truncating cast of it. zval is a
           zdouble, so `(int64_t)zval == 0` reads every float constant with
           magnitude below 1 as zero — `x / (1.0/256.0)` (math_fix16.h's
           FIX16_FROM_FLOAT) warned and then folded the whole division to a
           literal zero. An integer literal 0 still has zval == 0.0, so the
           direct comparison keeps the integer case exactly as it was. */
        if ((node->ast_type == OP_DIV || node->ast_type == OP_MOD)
            && R && R->ast_type == AST_LITERAL
            && R->zval == 0) {
            warningfmt_at("division-by-zero", node->filename, node->line,
                "Division by zero, result set to be zero");
            Type *t = node->type ? node->type
                    : (L && L->type ? L->type : type_int);
            return ast_literal(t, (zdouble)0);
        }
        /* A mixed expression can have an unrepresentable integer
           intermediate below the current node (for example
           `(long + 0.0) - long`).  The ordinary literal-pair path cannot see
           through that subtree, so evaluate the complete constant tree with
           exact integer leaves before materialising the final result. */
        if (contains_decimal_literal(node)) {
            long double exact;
            if (eval_decimal_exact(node, &exact)
                && (is_compare_op(node->ast_type)
                    || (long double)(zdouble)exact == exact)) {
                Type *t = is_compare_op(node->ast_type) ? type_int
                        : (node->type ? node->type : type_double);
                return ast_literal(t, (zdouble)exact);
            }
        }
        /* Shift count out of range. C leaves over-width shifts as
           undefined behaviour; legacy folded to zero to match user
           intent. Width comes from the LHS operand's type. */
        if ((node->ast_type == OP_SSHL || node->ast_type == OP_USHL
          || node->ast_type == OP_SSHR || node->ast_type == OP_USHR)
            && R && R->ast_type == AST_LITERAL
            && L && L->type) {
            int width = 0;
            Kind k = L->type->kind;
            /* Integer promotion: char and short shift as int, so only
               counts >= the PROMOTED width are out of range. Folding
               `byte << 8` to zero silently deleted valid code like
               `(dig[0] << 8) | dig[1]`. */
            if      (k == KIND_CHAR || k == KIND_SHORT
                  || k == KIND_INT || k == KIND_PTR) width = 16;
            else if (k == KIND_LONG || k == KIND_CPTR) width = 32;
            else if (k == KIND_LONGLONG) width = 64;
            int64_t shamt = node_int_value(R);
            /* A kind with no width still must not reach the host shift.
               An unknown width is out of range. */
            if (width == 0 || shamt < 0 || shamt >= width) {
                const char *dir = (node->ast_type == OP_SSHL
                                || node->ast_type == OP_USHL)
                                ? "Left" : "Right";
                warningfmt_at("limited-range",
                    node->filename, node->line,
                    "%s shifting by more than size of object, changed to zero",
                    dir);
                return fold_int_literal(node, L->type, 0);
            }
        }
        if (L && R && L->ast_type == AST_LITERAL && R->ast_type == AST_LITERAL) {
            /* Use decimal arithmetic when either operand is a float /
               fixed-point literal. Preserves zdouble precision; the
               integer fold would otherwise truncate (e.g.
               `0.1 + 0.2` → 0 instead of 0.3). */
            int decimal = (L->type && kind_is_decimal(L->type->kind))
                       || (R->type && kind_is_decimal(R->type->kind));
            if (decimal) {
                if (!integer_literal_fits_zdouble(L)
                    || !integer_literal_fits_zdouble(R))
                {
                    long double exact;
                    /* An intermediate may be unrepresentable in zdouble
                       while the complete expression is representable after
                       cancellation.  This is particularly important for a
                       static initializer under Z88DK_TEST_ZDOUBLE_FLOAT. */
                    if (!eval_decimal_exact(node, &exact)
                        || (!is_compare_op(node->ast_type)
                            && (long double)(zdouble)exact != exact))
                        return node;
                    Type *t = is_compare_op(node->ast_type) ? type_int
                            : (node->type ? node->type : L->type);
                    return ast_literal(t ? t : type_int, (zdouble)exact);
                }
                zdouble lv = L->zval, rv = R->zval, dv;
                if (try_fold_binop_decimal(node->ast_type, lv, rv, &dv)) {
                    /* A comparison yields int (0/1) — force int so the
                       literal isn't re-encoded as a DOUBLE 1.0/0.0 (IEEE
                       0x3F800000). Arithmetic keeps the operand type. */
                    Type *t = is_compare_op(node->ast_type) ? type_int
                            : (node->type ? node->type : L->type);
                    return ast_literal(t ? t : type_int, dv);
                }
            } else {
                int64_t l, r, v;
                int fold_op = node->ast_type;
                /* `>>` is parsed OP_SSHR unconditionally; for an unsigned
                   LHS it shifts LOGICALLY (and the runtime lowers both to
                   the logical IR_SHR). Fold logically so `0x8000…ULL >> 1`
                   zero-fills (0x4000…) instead of sign-extending (0xC000…). */
                if (fold_op == OP_SSHR && L->type && L->type->isunsigned)
                    fold_op = OP_USHR;
                /* Comparisons need the usual arithmetic conversions applied
                   to the operands' common type; the raw signed-int64 path
                   below mis-handles mixed signedness (e.g. int vs unsigned
                   int at the 0x8000 boundary). Result type is always int. */
                if (is_compare_op(fold_op)) {
                    l = node_int_value(L);
                    r = node_int_value(R);
                    if (try_fold_compare(fold_op, l, r, L->type, R->type, &v))
                        return fold_int_literal(node, type_int, (uint64_t)v);
                } else if (fold_op == OP_ANDAND || fold_op == OP_OROR) {
                    /* Each operand is tested against zero. The result is int. */
                    l = fold_signed_bits(L);
                    r = fold_signed_bits(R);
                    if (try_fold_binop(fold_op, l, r, &v))
                        return fold_int_literal(node, type_int, (uint64_t)v);
                } else if (fold_op == OP_SSHR || fold_op == OP_USHR
                        || fold_op == OP_SSHL || fold_op == OP_USHL) {
                    /* Shifts use the promoted left operand only. An unsigned
                       count must not turn `>>` into a logical shift. */
                    if (fold_op == OP_SSHR)
                        l = fold_signed_bits(L), r = node_int_value(R);
                    else if (fold_op == OP_USHR)
                        l = fold_low_bits(node_int_value(L),
                                          fold_type_width(L->type)),
                        r = node_int_value(R);
                    else
                        l = fold_signed_bits(L), r = fold_signed_bits(R);
                    if (try_fold_binop(fold_op, l, r, &v)) {
                        Type *t = fold_shift_type(node->type, L->type);
                        /* Register width first (32 bits for a far pointer),
                           then the 24-bit value. */
                        v = fold_integer_result(v, t);
                        if (L->type && L->type->kind == KIND_CPTR)
                            v = fold_integer_result(v, L->type);
                        return fold_int_literal(node, t, (uint64_t)v);
                    }
                } else if ((L->type && !kind_is_integer(L->type->kind))
                        || (R->type && !kind_is_integer(R->type->kind))) {
                    /* Pointer arithmetic keeps the pointer type. Folding a
                       far address as int drops the bank. */
                    l = fold_signed_bits(L);
                    r = fold_signed_bits(R);
                    if (try_fold_binop(fold_op, l, r, &v)) {
                        /* Parse-time fold runs before node->type is
                           stamped. A far add or subtract is still a far
                           pointer, so the 24-bit mask applies. Typing it
                           as a long keeps bit 24, and a later cast to
                           unsigned long then disagrees with the value a
                           load would produce. A near pointer stays on the
                           integer common type. */
                        Type *t = node->type;
                        if (!t && (fold_op == OP_ADD || fold_op == OP_SUB)) {
                            if (L->type && L->type->kind == KIND_CPTR)
                                t = L->type;
                            else if (R->type && R->type->kind == KIND_CPTR)
                                t = R->type;
                        }
                        if (!t)
                            t = fold_common_integer_type(L->type, R->type);
                        /* ptr - ptr is an element count. The IR scales a
                           live subtraction; a folded literal has to do it. */
                        if (fold_op == OP_SUB
                            && L->type && R->type
                            && !kind_is_integer(L->type->kind)
                            && !kind_is_integer(R->type->kind)) {
                            int elem = (L->type->ptr && L->type->ptr->size > 0)
                                     ? L->type->ptr->size : 1;
                            if (elem > 1)
                                v /= elem;
                            t = type_int;
                        }
                        v = fold_integer_result(v, t);
                        /* A near address wraps at 16 bits. A far address
                           keeps its bank; the literal scaler masks that
                           to 24 bits. */
                        if (t && t->kind == KIND_PTR)
                            v = (int64_t)((uint64_t)v & 0xffffu);
                        return fold_int_literal(node, t ? t : type_int,
                                                 (uint64_t)v);
                    }
                } else {
                    /* Arithmetic and bitwise ops run in the common type.
                       Read each operand at its own width, then convert.
                       `(-1) / 2u` is 32767. `(16384 * 2) / 2u` is 16384. */
                    Type *t = (node->type && kind_is_integer(node->type->kind)
                               && node->type->kind != KIND_CHAR)
                              ? node->type
                              : fold_common_integer_type(L->type, R->type);
                    int width, uns;
                    fold_promoted_int_type(t, &width, &uns);
                    l = fold_as_common(fold_signed_bits(L), width, uns);
                    r = fold_as_common(fold_signed_bits(R), width, uns);
                    if (fold_converted_binop(fold_op, l, r, uns, &v)) {
                        v = fold_integer_result(v, t);
                        return fold_int_literal(node, t ? t : type_int,
                                                 (uint64_t)v);
                    }
                }
            }
        }
        return node;
    }

    /* `cond ? a : b` with a literal cond and a literal in the selected
       arm. Only ONE arm is evaluated, so replacing the ternary by that
       arm is correct whatever the other arm contains. Gated on the
       selected arm already being a literal: that keeps this a pure
       constant fold, and leaves every non-constant shape to
       ast_dead_code (which performs the same collapse later in
       ast_opt_run). It matters here because constexpr() folds a
       constant expression with THIS pass alone — without it,
       `char buf[C ? X : Y]` was rejected as "Expecting constant
       expression". The arm is returned verbatim, exactly as
       ast_dead_code returns it. */
    case AST_TERNARY: {
        Node *cinner = node->cond;
        while (cinner && cinner->ast_type == OP_DEREF) cinner = cinner->operand;
        int t = literal_truthy(cinner);
        if (t == 1 && node->then && node->then->ast_type == AST_LITERAL)
            return node->then;
        if (t == 0 && node->els && node->els->ast_type == AST_LITERAL)
            return node->els;
        return node;
    }

    default:
        return node;
    }
}

/* ----- Algebraic identities ------------------------------------------ */

/* True if `node` is an AST_LITERAL of integer kind whose value equals
   `target`. Pointer-typed literals don't qualify (a constant address is
   not the integer 0). */
static int is_int_literal(Node *node, int64_t target)
{
    if (!node || node->ast_type != AST_LITERAL) return 0;
    if (node->type) {
        Kind k = node->type->kind;
        if (k != KIND_INT && k != KIND_CHAR && k != KIND_SHORT &&
            k != KIND_LONG && k != KIND_LONGLONG) return 0;
    }
    return node_int_value(node) == target;
}

/* True if `op` is a relational/equality comparison, i.e. produces 0/1. */
static int is_comparison_op(int op)
{
    return op == OP_EQ || op == OP_NE || op == OP_LT || op == OP_LE
        || op == OP_GT || op == OP_GE;
}

/* Predicate-flip for De Morgan's on `!(a cmp b)`. */
static int negate_comparison_op(int op)
{
    switch (op) {
    case OP_EQ: return OP_NE;
    case OP_NE: return OP_EQ;
    case OP_LT: return OP_GE;
    case OP_LE: return OP_GT;
    case OP_GT: return OP_LE;
    case OP_GE: return OP_LT;
    }
    return op;
}

/* Reflect a comparison around its operands: `a OP b` ↔ `b OP' a`.
   EQ/NE are symmetric; LT↔GT, LE↔GE swap direction. */
static int reflect_comparison_op(int op)
{
    switch (op) {
    case OP_LT: return OP_GT;
    case OP_LE: return OP_GE;
    case OP_GT: return OP_LT;
    case OP_GE: return OP_LE;
    }
    return op;
}

static int range_fold_op(int op, int above)
{
    if (above) {
        switch (op) {
        case OP_LT: case OP_LE: case OP_NE: return 1;
        case OP_GT: case OP_GE: case OP_EQ: return 0;
        }
    } else {
        switch (op) {
        case OP_GT: case OP_GE: case OP_NE: return 1;
        case OP_LT: case OP_LE: case OP_EQ: return 0;
        }
    }
    return -1;
}

static uint64_t range_low_mask(int bits)
{
    if (bits >= 64)
        return UINT64_MAX;
    if (bits <= 0)
        return 0;
    return ((uint64_t)1 << bits) - 1;
}

/* Constant after conversion to an unsigned type of `width` bits. */
static uint64_t lit_mod_unsigned(Type *rhs, int64_t raw, int width)
{
    int rw = fold_type_width(rhs);
    uint64_t bits = rhs->isunsigned ? (uint64_t)fold_low_bits(raw, rw)
                                    : (uint64_t)fold_sext(raw, rw);

    return bits & range_low_mask(width);
}

/* For `lhs OP literal`, return 1 (always true), 0 (always false), or -1.
   The literal is converted into the common type first. Fold only when
   every converted value of lhs compares the same way. (int)INT_MIN
   against an unsigned int of the same rank is 32768u and must not fold.
   A signed value converted to a wider unsigned type occupies two
   intervals, so a constant in the gap is not folded. Equality at either
   end of one interval stays unfolded. Same rule as sccz80 check_range. */
static int range_elide_compare(int op, Type *lhs, Type *rhs, int64_t raw)
{
    Type *common;
    int lb, cw, cu;

    if (!lhs || !rhs || !kind_is_integer(lhs->kind) || !kind_is_integer(rhs->kind))
        return -1;
    lb = fold_type_width(lhs);
    common = promote_types(integer_promote_type(lhs), integer_promote_type(rhs));
    if (!common || !kind_is_integer(common->kind))
        return -1;
    cw = fold_type_width(common);
    if (lb <= 0 || cw <= 0)
        return -1;
    cu = common->isunsigned;

    /* Sign-extended negatives and the non-negative values are not one
       interval. `<` is not the same answer for both. */
    if (cu && !lhs->isunsigned && lb < cw)
        return -1;

    if (cu) {
        uint64_t hi = lhs->isunsigned ? (range_low_mask(lb) & range_low_mask(cw))
                                      : range_low_mask(cw);
        uint64_t cmod = lit_mod_unsigned(rhs, raw, cw);

        if (cmod > hi)
            return range_fold_op(op, 1);
        return -1;
    }

    {
        int64_t lo, hi, cs;
        int rw = fold_type_width(rhs);

        if (lhs->isunsigned) {
            /* An unsigned 64-bit value does not fit in a signed common
               type on this target; usual arithmetic conversions keep it
               unsigned. */
            if (lb >= 63)
                return -1;
            lo = 0;
            hi = (int64_t)range_low_mask(lb);
        } else if (lb >= 64) {
            lo = INT64_MIN;
            hi = INT64_MAX;
        } else {
            lo = -(int64_t)((uint64_t)1 << (lb - 1));
            hi = (int64_t)(((uint64_t)1 << (lb - 1)) - 1);
        }
        /* A 64-bit unsigned literal is not a positive int64. The signed
           common type cannot represent every such value. */
        if (rhs->isunsigned && rw >= 64)
            return -1;
        cs = rhs->isunsigned ? fold_low_bits(raw, rw) : fold_sext(raw, rw);
        if (cs > hi)
            return range_fold_op(op, 1);
        if (cs < lo)
            return range_fold_op(op, 0);
    }
    return -1;
}

/* True if `op` is guaranteed to produce a 0/1 boolean result. Used to
   decide when `cond ? 1 : 0` collapses to `cond`. */
static int is_boolean_op(int op)
{
    return is_comparison_op(op)
        || op == OP_OROR || op == OP_ANDAND || op == OP_LNEG;
}

/* Conservative side-effect-free predicate: reading a non-volatile local
   or global, computing arithmetic over those, or taking an address. Any
   pre/post-step, assignment, function call, or unrecognised node is
   rejected. Exported (ccdefs.h) — ir_build's store-operand reordering uses
   it to prove the LHS address can be built before the RHS. */
int is_side_effect_free(Node *n)
{
    if (!n) return 1;
    switch (n->ast_type) {
    case AST_LITERAL:
    case AST_STR_LIT:
    case AST_LOCAL_VAR:
    case AST_GLOBAL_VAR:
    case AST_LABEL:
        return 1;
    case OP_NEG: case OP_COMP: case OP_LNEG:
    case OP_CAST:
    case OP_SIZEOF:
        return is_side_effect_free(n->operand);
    case OP_ADDR: case AST_ADDR:
        return 1;        /* &x doesn't actually read x */
    case OP_DEREF: case AST_DEREF: {
        /* Reading volatile memory is the only side effect of a deref.
           normalize_types attaches the post-deref type to the node,
           so `node->type->isvolatile` covers both `volatile int v; v`
           (the rvalue load of a volatile local) and `volatile int *p;
           *p` (deref of a pointer-to-volatile). The pointer expression
           must also be SEF (e.g. no embedded function call). */
        if (n->type && n->type->isvolatile) return 0;
        /* For symbol rvalue loads where normalize_types couldn't run
           or didn't propagate volatility, fall back to checking the
           SYMBOL's ctype. */
        Node *o = n->operand;
        if (o && (o->ast_type == AST_LOCAL_VAR || o->ast_type == AST_GLOBAL_VAR)) {
            SYMBOL *s = o->sym;
            if (s && s->ctype && s->ctype->isvolatile) return 0;
        }
        return is_side_effect_free(n->operand);
    }
    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV: case OP_MOD:
    case OP_AND: case OP_OR:  case OP_XOR:
    case OP_EQ:  case OP_NE:
    case OP_LT:  case OP_LE: case OP_GT: case OP_GE:
    case OP_SSHR: case OP_SSHL: case OP_USHR: case OP_USHL:
    case OP_OROR: case OP_ANDAND:
        return is_side_effect_free(n->left) && is_side_effect_free(n->right);
    case AST_TERNARY:
        return is_side_effect_free(n->cond)
            && is_side_effect_free(n->then)
            && is_side_effect_free(n->els);
    case AST_FUNC_CALL: {
        /* A call to a function that only computes a result (pure_fn: no store, no call that
           has an effect, no volatile access, and it terminates) is as free of side effects as
           its arguments are. That lets `0 * f(x)` and `0 & f(x)` fold to 0 and an unused
           `f(x)` be dropped: tiny-AES's Multiply(x, 0x0e) has a term
           `(y>>4 & 1) * xtime(xtime(xtime(xtime(x))))` whose multiplier is a constant 0. */
        int na = n->args ? (int)array_len(n->args) : 0;
        int np;

        if (!n->sym || !sym_is_pure(n->sym) || opt_disabled("pure-call") || opt_disabled("pure-sef"))
            return 0;
        np = n->sym->ctype && n->sym->ctype->parameters ? (int)array_len(n->sym->ctype->parameters) : 0;
        if (na != np) return 0;
        for (int i = 0; i < na; i++)
            if (!is_side_effect_free(array_get_byindex(n->args, i)))
                return 0;
        return 1;
    }
    default:
        return 0;
    }
}

/* Structural equivalence over the SEF subset. Two nodes are "equivalent"
   if evaluating them in sequence yields the same value. Conservative —
   only matches the exact node forms is_side_effect_free handles, plus a
   value match for literals. */
static int nodes_equivalent(Node *a, Node *b)
{
    if (a == b) return 1;
    if (!a || !b) return 0;
    if (a->ast_type != b->ast_type) return 0;

    switch (a->ast_type) {
    case AST_LITERAL:
    case AST_STR_LIT:
        /* Compare floating literals as values: the int64_t cast truncates,
           so 1.5 and 1.2 would both reduce to 1 and count as the same node. */
        if ((a->type && kind_is_floating(a->type->kind))
            || (b->type && kind_is_floating(b->type->kind)))
            return a->zval == b->zval;
        return node_int_bits(a) == node_int_bits(b);
    case AST_LOCAL_VAR:
    case AST_GLOBAL_VAR:
        return a->sym == b->sym;
    case OP_DEREF: case AST_DEREF:
        /* A BITFIELD read carries its position in the node's TYPE, not in the
           address: two fields sharing a storage unit have identical operands
           and differ only in bit_offset/bit_size. Comparing the operands alone
           made `r->rate` and `r->flag` equivalent, and cse-synth then replaced
           the second read with the first field's value (a 1-bit flag read back
           as its 12-bit neighbour). */
        if ((a->type && a->type->bit_size > 0)
            || (b->type && b->type->bit_size > 0)) {
            if (!a->type || !b->type) return 0;
            if (a->type->bit_size != b->type->bit_size
                || a->type->bit_offset != b->type->bit_offset) return 0;
        }
        return nodes_equivalent(a->operand, b->operand);
    case OP_CAST:
        /* A CAST's VALUE is its target type, not just its operand. Comparing
           operands alone made `(unsigned char)(v >> 3)` and
           `(unsigned int)(v >> 3)` equivalent, so ast_cse substituted the byte
           for the int and the wider read silently came back truncated —
           35535 read back as 207. Exactly the bitfield bug above, one node
           type along: same address, different width. */
        if (!a->type || !b->type) return 0;
        if (a->type->kind != b->type->kind) return 0;
        if (a->type->size != b->type->size) return 0;
        if (a->type->isunsigned != b->type->isunsigned) return 0;
        return nodes_equivalent(a->operand, b->operand);
    case OP_NEG: case OP_COMP: case OP_LNEG:
    case OP_ADDR:  case AST_ADDR:
        return nodes_equivalent(a->operand, b->operand);
    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV: case OP_MOD:
    case OP_AND: case OP_OR:  case OP_XOR:
    case OP_EQ:  case OP_NE:
    case OP_LT:  case OP_LE: case OP_GT: case OP_GE:
    case OP_SSHR: case OP_SSHL: case OP_USHR: case OP_USHL:
    case OP_OROR: case OP_ANDAND:
        return nodes_equivalent(a->left, b->left)
            && nodes_equivalent(a->right, b->right);
    default:
        return 0;
    }
}

/* Unary simplifications (rules 1 + 2):
     - `!(a cmp b)` → `a !cmp b`              (De Morgan on comparison)
     - `-(-x)` → `x`                          (involutive)
     - `~~x`   → `x`                          (involutive)
     - `!!!x`  → `!x`                         (three-NOT collapse)
   `!!x → x` is *not* applied: `!!` is a 0/1 boolean coercion, not
   identity. ast_fold_constants already handles unary-on-literal so we
   don't repeat that here. */
static Node *try_simplify_unop(Node *node)
{
    int op = node->ast_type;
    Node *o = node->operand;
    if (!o) return node;

    /* Involutive: `-(-x)` and `~~x`. */
    if (op == OP_NEG  && o->ast_type == OP_NEG  && o->operand) return o->operand;
    if (op == OP_COMP && o->ast_type == OP_COMP && o->operand) return o->operand;

    /* `!(a cmp b)` → flipped comparison. */
    if (op == OP_LNEG && is_comparison_op(o->ast_type)) {
        o->ast_type = negate_comparison_op(o->ast_type);
        return o;
    }

    /* `!!!x` → `!x`. (Outer LNEG with operand LNEG(LNEG(x)).) */
    if (op == OP_LNEG && o->ast_type == OP_LNEG
        && o->operand && o->operand->ast_type == OP_LNEG) {
        return o->operand;
    }

    return node;
}

/* Ternary simplification (rule 3): `cond ? 1 : 0` → `cond` when cond is
   guaranteed boolean (otherwise the values differ — `2 ? 1 : 0` is 1 but
   `2` is 2). `cond ? 0 : 1` → `!cond` under the same precondition. */
static Node *try_simplify_ternary(Node *node)
{
    Node *c = node->cond;
    Node *t = node->then;
    Node *e = node->els;
    if (!c || !t || !e) return node;

    int t_one  = is_int_literal(t, 1);
    int t_zero = is_int_literal(t, 0);
    int e_one  = is_int_literal(e, 1);
    int e_zero = is_int_literal(e, 0);
    if (!t_one && !t_zero) return node;
    if (!e_one && !e_zero) return node;

    /* Peel a single OP_DEREF rvalue wrap before classifying cond. */
    Node *cinner = c;
    while (cinner && cinner->ast_type == OP_DEREF) cinner = cinner->operand;
    if (!cinner || !is_boolean_op(cinner->ast_type)) return node;

    if (t_one && e_zero) return c;       /* cond ? 1 : 0 → cond */
    if (t_zero && e_one) {
        Node *neg = calloc(1, sizeof(Node));
        neg->ast_type = OP_LNEG;
        neg->operand = c;
        neg->type = node->type;
        neg->filename = node->filename;
        neg->line = node->line;
        neg->level = node->level;
        neg->block = node->block;
        return try_simplify_unop(neg);
    }
    return node;
}

/* Try a couple of identities for binary ops where one side is a
   literal. Returns the replacement node, or `node` unchanged. */
static Node *try_simplify_binop(Node *node)
{
    Node *l = node->left;
    Node *r = node->right;
    int   op = node->ast_type;

    /* Rule 4: self-equivalence on side-effect-free operands.
         x - x   → 0      x ^ x   → 0
         x == x  → 1      x != x  → 0
         x <  x  → 0      x >  x  → 0
         x <= x  → 1      x >= x  → 1
         x &  x  → x      x |  x  → x
       OP_DIV / OP_MOD avoided: trapping when x == 0.

       FLOATING OPERANDS ARE EXCLUDED. None of these identities hold once a
       NaN can reach them: NaN-NaN is NaN not 0, and NaN compares false
       against itself so `x == x` / `x <= x` / `x >= x` are 0 and `x != x`
       is 1 -- the exact inverse of what the table says. `x != x` is the
       canonical isnan() idiom, so folding it to 0 silently deletes a NaN
       test. Inf breaks the arithmetic ones too (Inf-Inf is NaN). Only the
       two IEEE formats can hold a NaN, but the rule is type-driven rather
       than format-driven: a fold that is wrong under -fp-mode=ieee should
       not be silently reinstated by the default format. */
    if (l && r && nodes_equivalent(l, r) && is_side_effect_free(l)
        && !(l->type && kind_is_floating(l->type->kind))
        && !(r->type && kind_is_floating(r->type->kind))) {
        Type *t_int = node->type ? node->type : type_int;
        Type *t_op  = node->type ? node->type : (l->type ? l->type : type_int);
        switch (op) {
        case OP_SUB:
        case OP_XOR:
            return ast_literal(t_op, (zdouble)0);
        case OP_NE:
        case OP_LT:
        case OP_GT:
            return ast_literal(t_int, (zdouble)0);
        case OP_EQ:
        case OP_LE:
        case OP_GE:
            return ast_literal(t_int, (zdouble)1);
        case OP_AND:
        case OP_OR:
            return l;
        }
    }

    /* Identities involving 0 on either side. */
    if (is_int_literal(r, 0)) {
        switch (op) {
        case OP_ADD: case OP_SUB:
        case OP_OR:  case OP_XOR:
        case OP_SSHR: case OP_SSHL:
        case OP_USHR: case OP_USHL:
            return l;          /* x + 0, x - 0, x | 0, x ^ 0, x >> 0, x << 0 → x */
        case OP_MULT:
        case OP_AND:
            /* x * 0 / x & 0 → 0, only when x has no side effect. */
            if (is_side_effect_free(l)) return r;
            break;
        /* NOT `x || 0 → x`: the result of || is a normalised 0/1 bool, but
           x can be any nonzero value (or a wide/float whose low word is 0).
           `int r = x || 0` proved this folds to the raw x. Build the OROR. */
        case OP_ANDAND:
            if (is_side_effect_free(l)) return r;   /* x && 0 → 0 */
            break;
        }
    }
    if (is_int_literal(l, 0)) {
        switch (op) {
        case OP_ADD:
        case OP_OR:  case OP_XOR:
            return r;          /* 0 + x, 0 | x, 0 ^ x → x */
        case OP_MULT:
        case OP_AND:
            if (is_side_effect_free(r)) return l;   /* 0 * x / 0 & x → 0 */
            break;
        /* NOT `0 || x → x`: result is a normalised 0/1 bool, not raw x. */
        case OP_ANDAND:
            return l;          /* 0 && x → 0 (x not evaluated; 0 side-effect-free) */
        }
    }

    /* Identities involving 1. */
    if (is_int_literal(r, 1)) {
        switch (op) {
        case OP_MULT:
        case OP_DIV:
            return l;          /* x * 1, x / 1 → x */
        }
    }
    if (is_int_literal(l, 1)) {
        if (op == OP_MULT) return r;   /* 1 * x → x */
    }

    /* x * -1 / x / -1 → -x. */
    if (is_int_literal(r, -1)) {
        if (op == OP_MULT || op == OP_DIV) {
            Node *neg = calloc(1, sizeof(Node));
            neg->ast_type = OP_NEG;
            neg->operand = l;
            neg->type = node->type;
            neg->filename = node->filename;
            neg->line = node->line;
            neg->level = node->level;
            neg->block = node->block;
            return neg;
        }
    }

    /* Rule 5: mask saturate. For sccz80 ints/shorts (16-bit) and
       unsigned char (8-bit), a mask of all-ones is a no-op; an OR
       against all-ones produces all-ones. We exclude signed char
       because promotion to int sign-extends, and `signed_char & 0xFF`
       would clip the sign-extended high byte and change the value. */
    if (r && r->ast_type == AST_LITERAL && l && l->type
        && (op == OP_AND || op == OP_OR)) {
        int64_t v = node_int_value(r);
        Kind k = l->type->kind;
        int64_t all_bits = 0;
        int known = 0;
        if (k == KIND_INT || k == KIND_SHORT) {
            all_bits = 0xFFFF; known = 1;
        } else if (k == KIND_CHAR && l->type->isunsigned) {
            all_bits = 0xFF; known = 1;
        }
        if (known && (v & 0xFFFFLL) == (all_bits & 0xFFFFLL)) {
            if (op == OP_AND) return l;
            if (op == OP_OR && is_side_effect_free(l)) return r;
        }
    }

    /* Negative-literal flip: `e + (-N)` → `e - N` and `e - (-N)` → `e + N`.
       Cosmetic — easier to read and matches what a programmer would
       write. Doesn't affect codegen semantics. */
    if (r && r->ast_type == AST_LITERAL && node_int_value(r) < 0
        && (op == OP_ADD || op == OP_SUB)) {
        /* Negate in unsigned arithmetic. Signed negation of
           INT64_MIN (the literal 0x8000000000000000ull) is undefined. */
        Node *neg_lit = ast_literal_int(r->type ? r->type : type_int,
                                        0ull - (uint64_t)node_int_value(r));
        Node *flipped = calloc(1, sizeof(Node));
        flipped->ast_type = (op == OP_ADD) ? OP_SUB : OP_ADD;
        flipped->left = l;
        flipped->right = neg_lit;
        flipped->type = node->type;
        flipped->filename = node->filename;
        flipped->line = node->line;
        flipped->level = node->level;
        flipped->block = node->block;
        return flipped;
    }

    /* Canonical-form swap: for commutative ops, put the literal on the
       right. Doing this before reassociation lets the reassoc patterns
       below match `(e op C1) op C2` regardless of whether the inputs
       were `1 + x + 5` or `x + 1 + 5`. */
    if (l && r && l->ast_type == AST_LITERAL && r->ast_type != AST_LITERAL) {
        if (op == OP_ADD || op == OP_MULT
            || op == OP_AND || op == OP_OR || op == OP_XOR
            || op == OP_EQ  || op == OP_NE) {
            node->left = r;
            node->right = l;
            l = node->left;
            r = node->right;
        }
    }

    /* Range-elision for comparisons: `typed_operand OP literal` folds
       to 0 or 1 when every value of the operand, after the usual
       arithmetic conversions, compares the same way. Catches
       `unsigned char c; c == 256` (always false). A signed operand
       converted to a wider unsigned type is not one interval, so
       `signed char s; s < 300u` does not fold. We only fold when the
       typed operand is side-effect-free; otherwise we'd silently drop
       the side effect. The warning fires regardless so the user still
       hears about it. */
    if (is_comparison_op(op)) {
        Node *typed = NULL;
        Node *litnode = NULL;
        int cmp_op = op;
        if (r && r->ast_type == AST_LITERAL && l && l->ast_type != AST_LITERAL) {
            typed = l;
            litnode = r;
        } else if (l && l->ast_type == AST_LITERAL && r && r->ast_type != AST_LITERAL) {
            typed = r;
            litnode = l;
            cmp_op = reflect_comparison_op(op);
        }
        if (typed && typed->type && litnode) {
            int always = range_elide_compare(cmp_op, typed->type, litnode->type,
                                              node_int_value(litnode));
            if (always >= 0) {
                warningfmt_at("limited-range", node->filename, node->line,
                    "Due to limited range of data type, expression is always %s",
                    always ? "true" : "false");
                if (is_side_effect_free(typed)) {
                    return ast_literal(node->type ? node->type : type_int,
                                       (zdouble)always);
                }
            }
        }
    }

    /* Reassociate adjacent constants so left-associative chains fold.
       After the swap above, the canonical shape is `(L op C)`, so a
       chain like `(e op_inner C1) op_outer C2` is detectable directly. */
    if (r && r->ast_type == AST_LITERAL
        && l && (l->ast_type == OP_ADD || l->ast_type == OP_SUB
                 || l->ast_type == OP_MULT)
        && l->right && l->right->ast_type == AST_LITERAL) {
        int  inner_op = l->ast_type;
        /* Modulo 2^64. A signed add of two unsigned long long constants
           aborts under UBSan when the sum does not fit in int64: the
           negative-literal flip turns `(e - 0xa7be…ull) + 0x369a…ull`
           into `(e + 0x5841…) + 0x369a…`, and 0x5841… + 0x369a… overflows
           signed long. The low 64 bits match a signed add that does fit. */
        uint64_t IC = (uint64_t)node_int_value(l->right);
        uint64_t OC = (uint64_t)node_int_value(r);
        Node *e   = l->left;
        Node *new_op_node = NULL;
        uint64_t new_const = 0;
        int new_op = -1;

        if (op == OP_ADD && inner_op == OP_ADD) {
            new_op = OP_ADD; new_const = IC + OC;       /* (e + IC) + OC → e + (IC+OC) */
        } else if (op == OP_ADD && inner_op == OP_SUB) {
            new_op = OP_ADD; new_const = OC - IC;       /* (e - IC) + OC → e + (OC-IC) */
        } else if (op == OP_SUB && inner_op == OP_ADD) {
            new_op = OP_ADD; new_const = IC - OC;       /* (e + IC) - OC → e + (IC-OC) */
        } else if (op == OP_SUB && inner_op == OP_SUB) {
            new_op = OP_SUB; new_const = IC + OC;       /* (e - IC) - OC → e - (IC+OC) */
        } else if (op == OP_MULT && inner_op == OP_MULT) {
            new_op = OP_MULT; new_const = IC * OC;      /* (e * IC) * OC → e * (IC*OC) */
        }

        if (new_op != -1) {
            new_op_node = calloc(1, sizeof(Node));
            new_op_node->ast_type = new_op;
            new_op_node->left = e;
            new_op_node->right = ast_literal_int(node->type ? node->type : type_int,
                                                 new_const);
            new_op_node->type = node->type;
            new_op_node->filename = node->filename;
            new_op_node->line = node->line;
            new_op_node->level = node->level;
            new_op_node->block = node->block;
            /* Recurse so derived patterns (e.g. negative literal that
               came out of `IC - OC`) get further simplified. */
            return ast_simplify_algebraic(new_op_node);
        }
    }

    return node;
}

/* ----- Strength reduction ------------------------------------------- */

/* If `v` is a positive power of 2 in [1..32768], set *shift to its
   log2 and return 1. Else return 0. We bound at 32768 because that's
   the largest power of 2 that fits in a signed 16-bit int (well, 16384
   does — 32768 wraps to MIN_INT, but as a multiply factor it's fine).
   Caller should still respect the operand's bit width. */
int extract_pow2(int64_t v, int *shift)
{
    if (v <= 0) return 0;
    if (v & (v - 1)) return 0;  /* not a power of 2 */
    int s = 0;
    while ((((int64_t)1) << s) != v) {
        s++;
        if (s > 31) return 0;
    }
    *shift = s;
    return 1;
}

/* True if integer-class up to 32-bit (long included). Used to gate
   power-of-2 strength reduction for 32-bit ops where the resulting
   shift/mask sequence is cheaper than the runtime helper call. */
static int is_int_class_32(Node *n)
{
    if (!n || !n->type) return 0;
    Kind k = n->type->kind;
    return (k == KIND_INT || k == KIND_CHAR || k == KIND_SHORT
         || k == KIND_LONG);
}

/* True if the type is unsigned. NULL type → conservative (return 0). */
static int type_is_unsigned(Type *t)
{
    return t && t->isunsigned;
}

static Node *try_strength_reduce(Node *node)
{
    int op = node->ast_type;
    Node *l = node->left;
    Node *r = node->right;

    /* Commutative swap so the literal is on the right for OP_MULT.
       (DIV / MOD aren't commutative.) */
    if (op == OP_MULT && r && r->ast_type != AST_LITERAL
        && l && l->ast_type == AST_LITERAL) {
        Node *t = l; l = r; r = t;
        node->left = l;
        node->right = r;
    }

    if (!r || r->ast_type != AST_LITERAL) return node;
    /* The integer rewrite is valid only when the operation itself still
       produces an integer.  After the usual arithmetic conversions an
       integer operand multiplied or divided by a floating literal has a
       floating result, even if the integer side happens to be a power of
       two. */
    if (!is_int_class_32(node)) return node;
    if (!is_int_class_32(l)) return node;
    int is_long = (l->type->kind == KIND_LONG);

    int shift;
    int64_t v = node_int_value(r);
    if (!extract_pow2(v, &shift)) return node;
    if (shift == 0) return node;     /* x*1, x/1, x%1 — already in simplify */
    int shift_limit = is_long ? 31 : 15;
    if (shift > shift_limit) return node;

    switch (op) {
    case OP_MULT: {
        /* x * 2^N → x << N (signed-or-unsigned: same low bits). */
        Node *shl = calloc(1, sizeof(Node));
        shl->ast_type = OP_SSHL;
        shl->left = l;
        shl->right = ast_literal(type_int, (zdouble)shift);
        shl->type = node->type;
        shl->filename = node->filename;
        shl->line = node->line;
        shl->level = node->level;
        shl->block = node->block;
        return shl;
    }
    case OP_DIV:
        /* x / 2^N → x >> N — only safe when x is unsigned. Signed
           division rounds toward zero (`-1 / 2 == 0` in C), but
           arithmetic shift right rounds toward minus infinity
           (`-1 >> 1 == -1`). Skip for signed. */
        if (!type_is_unsigned(l->type)) return node;
        {
            Node *shr = calloc(1, sizeof(Node));
            shr->ast_type = OP_USHR;
            shr->left = l;
            shr->right = ast_literal(type_int, (zdouble)shift);
            shr->type = node->type;
            shr->filename = node->filename;
            shr->line = node->line;
            shr->level = node->level;
            shr->block = node->block;
            return shr;
        }
    case OP_MOD:
        /* x % 2^N → x & (2^N - 1) — only safe when x is unsigned.
           Signed mod takes the sign of x in C; bitwise AND doesn't. */
        if (!type_is_unsigned(l->type)) return node;
        {
            Node *and_node = calloc(1, sizeof(Node));
            and_node->ast_type = OP_AND;
            and_node->left = l;
            /* Mask literal type tracks the LHS width so the IR
               builder picks the right binop kind (long vs int). */
            Type *mask_type = is_long ? type_ulong : type_int;
            and_node->right = ast_literal_int(mask_type, (uint64_t)(v - 1));
            and_node->type = node->type;
            and_node->filename = node->filename;
            and_node->line = node->line;
            and_node->level = node->level;
            and_node->block = node->block;
            return and_node;
        }
    }
    return node;
}

/* Type-check pass — pure warnings, no rewrites. Emits the type-mismatch
   diagnostics at parse-equivalent points. Runs after const-prop + fold so
   a literal that came from propagation is treated the same as an explicit
   literal — i.e. we don't warn about `5 + ptr` when `5` was originally a
   constant variable.

   Cases handled:
   1. OP_MULT/OP_DIV/OP_MOD: signedness mismatch between non-literal
      operands.
   2. OP_EQ/NE/LT/LE/GT/GE: one side is a pointer, the other is a
      non-pointer non-literal.
   3. OP_ADD: non-pointer LHS + non-char pointer RHS, both non-literal
      ("converting integer type to pointer without cast"). The
      conventional `ptr + int` indexing pattern is silent, and
      `int + array` is plain pointer arithmetic too (arrays decay).
   4. OP_SUB: pointer minus pointer with non-matching element types
      (neither char-pointer).
   5. OP_CAST: KIND_CPTR narrowed to KIND_INT / KIND_PTR. */

static int tc_kind_is_pointer(Kind k)
{
    return k == KIND_PTR || k == KIND_CPTR || k == KIND_ARRAY;
}

static int tc_is_literal(Node *n)
{
    return n && (n->ast_type == AST_LITERAL || n->ast_type == AST_STR_LIT);
}

/* Pointee kind for a pointer/array type. Returns KIND_NONE when not a
   pointer-bearing type. */
static Kind tc_pointee_kind(Type *t)
{
    if (!t) return KIND_NONE;
    if (!tc_kind_is_pointer(t->kind)) return KIND_NONE;
    return t->ptr ? t->ptr->kind : KIND_NONE;
}

static void ast_typecheck_visit(const AstSlot *slot, void *ctx);

/* Per-node checks. Pure function of `node` and its already-stamped
   operand types; no recursion here — the caller (ast_typecheck_visit)
   walks children via ast_for_each_child. */
static void ast_typecheck_check_node(Node *node)
{
    switch (node->ast_type) {
    case OP_MULT: case OP_DIV: case OP_MOD:
    case OP_AND: case OP_OR: case OP_XOR:
    case OP_SSHL: case OP_SSHR: case OP_USHL: case OP_USHR: {
        Node *l = node->left, *r = node->right;
        /* Pointer operand on a non-arithmetic / non-comparison binop
           is invalid in C. Migrated from plnge2a's parser-side
           errorfmt — emits a fatal error keyed on the AST node's
           original source position. */
        if (l && r && l->type && r->type) {
            int lptr = tc_kind_is_pointer(l->type->kind);
            int rptr = tc_kind_is_pointer(r->type->kind);
            if (lptr || rptr) {
                errorfmt_at(node->filename, node->line, 1,
                    "Invalid pointer arithmetic");
                break;
            }
        }
        /* Signedness mismatch — only on mult/div/mod, not bitwise/
           shifts (those are unsigned-typed by intent in C). */
        if ((node->ast_type == OP_MULT || node->ast_type == OP_DIV
                                       || node->ast_type == OP_MOD)
            && l && r && l->type && r->type
            && !tc_is_literal(l) && !tc_is_literal(r)
            && (l->type->isunsigned != r->type->isunsigned)) {
            warningfmt_at("signedness", node->filename, node->line,
                "Operation on different signedness!");
        }
        break;
    }
    case OP_EQ: case OP_NE: case OP_LT: case OP_LE:
    case OP_GT: case OP_GE: {
        Node *l = node->left, *r = node->right;
        if (l && r && l->type && r->type) {
            int lptr = tc_kind_is_pointer(l->type->kind);
            int rptr = tc_kind_is_pointer(r->type->kind);
            if ((lptr && !rptr && !tc_is_literal(r))
             || (rptr && !lptr && !tc_is_literal(l))) {
                warningfmt_at("incompatible-pointer-types",
                    node->filename, node->line,
                    "Comparison of pointer with non-pointer value");
            }
        }
        break;
    }
    case OP_ADD: {
        Node *l = node->left, *r = node->right;
        if (l && r && l->type && r->type
            && !tc_is_literal(l) && !tc_is_literal(r)) {
            /* "int + ptr" with ptr being non-char-pointer is suspicious.
               The reflected `ptr + int` form is the usual indexing pattern
               and is silent. */
            int lptr = tc_kind_is_pointer(l->type->kind);
            int rptr = tc_kind_is_pointer(r->type->kind);
            if (!lptr && rptr && r->type->kind != KIND_ARRAY
                && tc_pointee_kind(r->type) != KIND_CHAR) {
                UT_string *str;
                utstring_new(str);
                utstring_printf(str,
                    "Converting integer type to pointer without cast. From ");
                type_describe(l->type, str);
                utstring_printf(str, " to ");
                type_describe(r->type, str);
                warningfmt_at("incompatible-pointer-types",
                    node->filename, node->line,
                    "%s", utstring_body(str));
                utstring_free(str);
            }
        }
        break;
    }
    case OP_SUB: {
        Node *l = node->left, *r = node->right;
        if (l && r && l->type && r->type
            && tc_kind_is_pointer(l->type->kind)
            && tc_kind_is_pointer(r->type->kind)) {
            Kind lp = tc_pointee_kind(l->type);
            Kind rp = tc_pointee_kind(r->type);
            if (lp != rp && lp != KIND_CHAR && rp != KIND_CHAR) {
                UT_string *str;
                utstring_new(str);
                utstring_printf(str,
                    "Pointer arithmetic with non-matching types: ");
                type_describe(l->type, str);
                utstring_printf(str, " - ");
                type_describe(r->type, str);
                warningfmt_at("incompatible-pointer-types",
                    node->filename, node->line,
                    "%s", utstring_body(str));
                utstring_free(str);
            }
        }
        break;
    }
    case OP_CAST: {
        /* Narrowing far→near pointer. node->type is the cast target
           (output), node->operand->type is the input. */
        if (node->type && node->operand && node->operand->type) {
            Kind src = node->operand->type->kind;
            Kind dst = node->type->kind;
            if (src == KIND_CPTR && (dst == KIND_INT || dst == KIND_PTR)) {
                warningfmt_at("incompatible-pointer-types",
                    node->filename, node->line,
                    "Narrowing pointer from far to near");
            }
        }
        break;
    }
    default:
        break;
    }
}

static void ast_typecheck_visit(const AstSlot *slot, void *ctx)
{
    Node *n = ast_slot_get(slot);
    if (!n) return;
    ast_typecheck_check_node(n);
    ast_for_each_child(n, ast_typecheck_visit, ctx);
}

Node *ast_typecheck(Node *root)
{
    AstSlot s = { .direct = &root };
    ast_typecheck_visit(&s, NULL);
    return root;
}

static void sr_visit(const AstSlot *slot, void *ctx)
{
    (void)ctx;
    Node *n = ast_slot_get(slot);
    if (!n) return;
    Node *r = ast_strength_reduce(n);
    if (r != n) ast_slot_set(slot, r);
}

Node *ast_strength_reduce(Node *node)
{
    if (!node) return NULL;
    ast_for_each_child(node, sr_visit, NULL);

    /* Targets: MULT / DIV / MOD with literal rhs that's a power of 2. */
    switch (node->ast_type) {
    case OP_MULT: case OP_DIV: case OP_MOD:
        return try_strength_reduce(node);
    default:
        return node;
    }
}

static void sa_visit(const AstSlot *slot, void *ctx)
{
    (void)ctx;
    Node *n = ast_slot_get(slot);
    if (!n) return;
    Node *r = ast_simplify_algebraic(n);
    if (r != n) ast_slot_set(slot, r);
}

Node *ast_simplify_algebraic(Node *node)
{
    if (!node) return NULL;
    ast_for_each_child(node, sa_visit, NULL);

    switch (node->ast_type) {
    case AST_TERNARY:
        return try_simplify_ternary(node);

    case OP_NEG: case OP_COMP: case OP_LNEG:
        return try_simplify_unop(node);

    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV: case OP_MOD:
    case OP_AND: case OP_OR:  case OP_XOR:
    case OP_EQ:  case OP_NE:
    case OP_LT:  case OP_LE: case OP_GT: case OP_GE:
    case OP_SSHR: case OP_SSHL: case OP_USHR: case OP_USHL:
    case OP_OROR: case OP_ANDAND:
        return try_simplify_binop(node);

    default:
        return node;
    }
}

/* ----- Dead-code elimination ----------------------------------------- */

/* True if `n` is an AST_LITERAL with non-zero integer value. Used to
   identify always-true conds. */
static int literal_truthy(Node *n)
{
    if (!n || n->ast_type != AST_LITERAL) return -1;
    if (!n->type) return (node_int_value(n) != 0);
    Kind k = n->type->kind;
    if (k == KIND_INT || k == KIND_CHAR || k == KIND_SHORT ||
        k == KIND_LONG || k == KIND_LONGLONG) {
        return node_int_value(n) != 0;
    }
    return -1;
}

/* True if control never falls out of `n`. A compound counts when its
   last live statement does: a nulled tail (code already dropped after
   an earlier return) does not hide that return. A constant if counts
   when the taken arm does. Both arms of an if count together. */
int ast_stmt_exits(Node *n)
{
    Node *c;
    int t;

    if (!n) return 0;
    switch (n->ast_type) {
    case AST_RETURN:
    case AST_JUMP:
        return 1;
    case AST_CRITICAL:
        return ast_stmt_exits(n->operand);
    case AST_COMPOUND_STMT: {
        int len = (int)array_len(n->stmts);
        int i;

        for (i = len - 1; i >= 0; i--) {
            Node *s = array_get_byindex(n->stmts, i);
            if (s) return ast_stmt_exits(s);
        }
        return 0;
    }
    case AST_IF:
    case AST_TERNARY:
        c = n->cond;
        while (c && c->ast_type == OP_DEREF) c = c->operand;
        t = literal_truthy(c);
        if (t == 1) return ast_stmt_exits(n->then);
        if (t == 0) return n->els ? ast_stmt_exits(n->els) : 0;
        if (n->els && ast_stmt_exits(n->then) && ast_stmt_exits(n->els))
            return 1;
        return 0;
    default:
        return 0;
    }
}

static int unconditionally_exits(Node *n)
{
    return ast_stmt_exits(n);
}

static void dc_visit(const AstSlot *slot, void *ctx)
{
    (void)ctx;
    Node *n = ast_slot_get(slot);
    if (!n) return;
    Node *r = ast_dead_code(n);
    if (r != n) ast_slot_set(slot, r);
}

/* A goto may target a label that is not a sibling. The label can sit
   inside the next statement. That statement stays. */
static void label_seek(const AstSlot *slot, void *ctx)
{
    int *found = (int *)ctx;
    Node *n;

    if (*found) return;
    n = ast_slot_get(slot);
    if (!n) return;
    if (n->ast_type == AST_LABEL) {
        *found = 1;
        return;
    }
    ast_for_each_child(n, label_seek, found);
}

static int node_contains_label(Node *n)
{
    int found = 0;

    if (!n) return 0;
    if (n->ast_type == AST_LABEL) return 1;
    ast_for_each_child(n, label_seek, &found);
    return found;
}

/* #231: rewrite `a = a op b` → `a op= b` when `a` is a side-effect-
   free lvalue (AST_LOCAL_VAR / AST_GLOBAL_VAR). Routes the walker
   through cg2_compound_assign, which has the save-address fastpath
   (#146/#147) and avoids re-walking the LHS expression as part of
   the RHS evaluation. Composes with #237 — both fastpaths produce
   the same shape for bare local long, so this just extends the
   benefit to integer / global / etc. */

static int binop_to_compound_op(int op)
{
    switch (op) {
    case OP_ADD:  return OP_AADD;
    case OP_SUB:  return OP_ASUB;
    case OP_MULT: return OP_AMULT;
    case OP_DIV:  return OP_ADIV;
    case OP_MOD:  return OP_AMOD;
    case OP_AND:  return OP_AAND;
    case OP_OR:   return OP_AOR;
    case OP_XOR:  return OP_AXOR;
    case OP_SSHL: case OP_USHL: return OP_ASSHL;
    case OP_SSHR: case OP_USHR: return OP_ASSHR;
    default: return -1;
    }
}

/* OP_ASSIGN's LHS is a bare AST_LOCAL_VAR / AST_GLOBAL_VAR (the
   address). The matching rvalue use on the RHS must be
   `OP_DEREF(bare lvalue)` — that's how the parser builds reads of
   simple variables. Reject anything else (including bare lvalue
   appearing directly on the RHS) so the rewrite is only applied
   when we're certain about the shape both sides take. */
static int bare_lvalue_same(Node *lhs, Node *rhs_use)
{
    if (!lhs || !rhs_use) return 0;
    if (rhs_use->ast_type != OP_DEREF || !rhs_use->operand) return 0;
    Node *peeled = rhs_use->operand;
    if (lhs->ast_type != peeled->ast_type) return 0;
    if (lhs->ast_type != AST_LOCAL_VAR && lhs->ast_type != AST_GLOBAL_VAR) return 0;
    return lhs->sym && lhs->sym == peeled->sym;
}

static void ca_visit(const AstSlot *slot, void *ctx);

Node *ast_compoundify_assign(Node *node)
{
    if (!node) return NULL;
    ast_for_each_child(node, ca_visit, NULL);

    if (node->ast_type == OP_ASSIGN && node->left && node->right) {
        Node *rhs = node->right;
        int compound_op = binop_to_compound_op(rhs->ast_type);
        /* A far pointer is 3 bytes in memory; the update in place writes 4. */
        int far_ptr = node->type && node->type->kind == KIND_CPTR
                      && (node->left->ast_type == AST_LOCAL_VAR || node->left->ast_type == AST_GLOBAL_VAR)
                      && !(node->left->ast_type == AST_LOCAL_VAR
                           && node->left->sym->ctype->kind == KIND_CPTR);
        if (compound_op != -1 && !far_ptr && rhs->left && rhs->right
            && bare_lvalue_same(node->left, rhs->left)) {
            /* Rewrite in place. cg2_compound_assign expects the
               LHS to be `(deref addr-expr)` (matching the parser-
               built compound-assign shape), so take the BINOP's
               left — which already is `(deref bare_lvalue)`. */
            node->ast_type = compound_op;
            node->left = rhs->left;
            node->right = rhs->right;
        }
    }
    return node;
}

/* Rewrite an unused unit boolean compound update into control flow:
 *
 *     x -= !cond;  ->  if (!cond) --x;
 *     x += !cond;  ->  if (!cond) ++x;
 *
 * This is only valid in statement context.  Restrict the lvalue to a
 * non-volatile bare local/global so moving its evaluation under the branch
 * cannot change observable accesses or complex-lvalue evaluation order.  The
 * result of the compound assignment is then genuinely unused, and the
 * pre-step has exactly the same stored value as the original update. */
static Node *bool_step_rewrite(Node *node)
{
    if (!node || (node->ast_type != OP_AADD && node->ast_type != OP_ASUB)
        || !node->left || !node->right
        || node->right->ast_type != OP_LNEG
        || !node->right->operand)
        return node;

    Node *lhs = node->left;
    if (lhs->ast_type != OP_DEREF || !lhs->operand
        || (lhs->operand->ast_type != AST_LOCAL_VAR
            && lhs->operand->ast_type != AST_GLOBAL_VAR)
        || !lhs->operand->sym || !lhs->type
        || !kind_is_integer(lhs->type->kind) || lhs->type->isvolatile)
        return node;

    /* The compound LHS is OP_DEREF(bare-lvalue), but pre/post-step lowering
       expects the bare local/global as its operand and performs the load/store
       itself. */
    Node *step = ast_uop(node->ast_type == OP_AADD ? OP_PRE_INC : OP_PRE_DEC,
                         lhs->operand);
    step->type = lhs->type;
    Node *replacement = ast_conditional(node->right, step, NULL);
    replacement->filename = node->filename;
    replacement->line = node->line;
    replacement->level = node->level;
    replacement->block = node->block;
    return replacement;
}

static void bool_step_walk(Node *node, int stmt_ctx);

static void bool_step_visit(const AstSlot *slot, void *ctx)
{
    (void)ctx;
    Node *n = ast_slot_get(slot);
    if (n) bool_step_walk(n, 0);
}

static void bool_step_walk(Node *node, int stmt_ctx)
{
    if (!node) return;
    switch (node->ast_type) {
    case AST_COMPOUND_STMT:
        for (int i = 0; i < (int)array_len(node->stmts); i++) {
            Node *s = array_get_byindex(node->stmts, i);
            if (!s) continue;
            Node *r = bool_step_rewrite(s);
            if (r != s) {
                array_set_byindex(node->stmts, i, r);
                s = r;
            }
            bool_step_walk(s, 1);
        }
        return;
    case AST_TERNARY:
        bool_step_walk(node->cond, 0);
        if (stmt_ctx) {
            node->then = bool_step_rewrite(node->then);
            node->els  = bool_step_rewrite(node->els);
        }
        bool_step_walk(node->then, stmt_ctx);
        bool_step_walk(node->els,  stmt_ctx);
        return;
    case AST_IF:
        bool_step_walk(node->cond, 0);
        node->then = bool_step_rewrite(node->then);
        node->els  = bool_step_rewrite(node->els);
        bool_step_walk(node->then, 1);
        bool_step_walk(node->els,  1);
        return;
    case AST_SWITCH:
        bool_step_walk(node->sw_expr, 0);
        bool_step_walk(node->sw_body, 1);
        return;
    case AST_RETURN:
        bool_step_walk(node->retval, 0);
        return;
    case AST_DECL:
        bool_step_walk(node->declvar, 0);
        return;
    case AST_CRITICAL:
        bool_step_walk(node->operand, 1);
        return;
    default:
        /* Only statement containers can expose an unused compound assign;
           expressions and their children are value context. */
        if (!stmt_ctx) ast_for_each_child(node, bool_step_visit, NULL);
        return;
    }
}

static Node *ast_bool_step(Node *root)
{
    if (root) bool_step_walk(root, 1);
    return root;
}

static void ca_visit(const AstSlot *slot, void *ctx)
{
    (void)ctx;
    Node *n = ast_slot_get(slot);
    if (!n) return;
    Node *r = ast_compoundify_assign(n);
    if (r != n) ast_slot_set(slot, r);
}

Node *ast_dead_code(Node *node)
{
    if (!node) return NULL;
    ast_for_each_child(node, dc_visit, NULL);

    switch (node->ast_type) {
    case AST_IF:
    case AST_TERNARY: {
        /* Peel a single OP_DEREF wrap that rvalue() may have added. */
        Node *cinner = node->cond;
        while (cinner && cinner->ast_type == OP_DEREF) cinner = cinner->operand;
        int t = literal_truthy(cinner);
        if (t == 1 && node->then) return node->then;
        if (t == 0) {
            if (node->els) return node->els;
            /* if(0) with no else: empty noop. Represent as empty
               compound to keep the statement-list shape. */
            Node *empty = calloc(1, sizeof(Node));
            empty->ast_type = AST_COMPOUND_STMT;
            empty->stmts = array_init(NULL);
            return empty;
        }
        return node;
    }

    case AST_COMPOUND_STMT: {
        /* Drop siblings between an unconditional exit and the next
           label. A sibling label starts live code again. A label inside
           a later statement is a target too, so that statement stays.
           The threading pass drops a label with no incoming jump. */
        int n = (int)array_len(node->stmts);
        int dead = 0;
        for (int i = 0; i < n; i++) {
            Node *s = array_get_byindex(node->stmts, i);
            if (s && s->ast_type == AST_LABEL)
                dead = 0;
            else if (dead && node_contains_label(s))
                dead = 0;
            if (dead) {
                array_set_byindex(node->stmts, i, NULL);
                continue;
            }
            if (s && unconditionally_exits(s)) dead = 1;
        }
        return node;
    }

    default:
        return node;
    }
}

/* ----- Jump threading + dead-label removal --------------------------- */

/*
 * Three local rewrites over AST_LABEL / AST_JUMP / AST_SWITCH_CASE,
 * iterated to fixed point:
 *
 *  (1) Trampoline aliasing.  A label whose immediate body is a single
 *      unconditional `goto L'` is a trampoline. All jumps to it are
 *      redirected to L'. Iterating handles `L1 -> L2 -> L3` chains.
 *
 *  (2) Jump-to-next.  A `goto L` whose immediate (skipping NULLs)
 *      successor in the same compound is `LABEL L` is a no-op; drop the
 *      goto.
 *
 *  (3) Unreferenced-label removal.  After (1) and (2), any LABEL whose
 *      use count is zero is dead; NULL it out.
 *
 * Use counts come from a single tree-walk that increments per
 * AST_JUMP and per AST_SWITCH_CASE.sw_label.
 *
 * Limited to label IDs that fit in a small dense table — sccz80 labels
 * are getlabel()-monotonic, often well under 1000 per function.
 */

typedef struct lbl_entry {
    int  label;
    int  uses;
    int  alias;     /* -1 if none, else target label after chain-resolve */
} lbl_entry;

typedef struct lbl_table {
    lbl_entry *entries;
    int n, cap;
} lbl_table;

static void lbl_init(lbl_table *t) { t->entries = NULL; t->n = 0; t->cap = 0; }
static void lbl_free(lbl_table *t) { free(t->entries); t->entries = NULL; t->n = 0; t->cap = 0; }

static lbl_entry *lbl_find(lbl_table *t, int label)
{
    for (int i = 0; i < t->n; i++) if (t->entries[i].label == label) return &t->entries[i];
    return NULL;
}

static lbl_entry *lbl_intern(lbl_table *t, int label)
{
    lbl_entry *e = lbl_find(t, label);
    if (e) return e;
    if (t->n == t->cap) {
        t->cap = t->cap ? t->cap * 2 : 8;
        t->entries = realloc(t->entries, sizeof(lbl_entry) * t->cap);
    }
    t->entries[t->n].label = label;
    t->entries[t->n].uses = 0;
    t->entries[t->n].alias = -1;
    return &t->entries[t->n++];
}

static void thread_count_uses(Node *node, lbl_table *t);

static void tcu_visit(const AstSlot *slot, void *ctx)
{
    Node *n = ast_slot_get(slot);
    if (n) thread_count_uses(n, (lbl_table *)ctx);
}

static void thread_count_uses(Node *node, lbl_table *t)
{
    if (!node) return;
    switch (node->ast_type) {
    case AST_LABEL:
        lbl_intern(t, node->label);   /* register so we can drop unused */
        break;
    case AST_JUMP:
        lbl_intern(t, node->label)->uses++;
        break;
    case AST_SWITCH_CASE:
        lbl_intern(t, node->sw_label)->uses++;
        break;
    case AST_SWITCH:
        if (node->sw_default_label)
            lbl_intern(t, node->sw_default_label)->uses++;
        if (node->sw_exit_label)
            lbl_intern(t, node->sw_exit_label)->uses++;
        break;
    default:
        break;
    }
    ast_for_each_child(node, tcu_visit, t);
}

/* Find the next non-NULL stmt in a compound, starting from idx. Returns
   the array index, or -1 if none. */
static int next_live_idx(array *stmts, int idx)
{
    int n = (int)array_len(stmts);
    for (int i = idx; i < n; i++) {
        if (array_get_byindex(stmts, i) != NULL) return i;
    }
    return -1;
}

/* Identify trampoline labels in this compound: a LABEL L immediately
   followed (skipping NULLs and other consecutive LABELs) by a single
   AST_JUMP L'. All such labels alias to L'. */
static void thread_find_trampolines_compound(array *stmts, lbl_table *t)
{
    int n = (int)array_len(stmts);
    for (int i = 0; i < n; i++) {
        Node *s = array_get_byindex(stmts, i);
        if (!s || s->ast_type != AST_LABEL) continue;
        /* Walk past consecutive labels (they share the same successor). */
        int j = i;
        while (j < n) {
            Node *t2 = array_get_byindex(stmts, j);
            if (!t2) { j++; continue; }
            if (t2->ast_type != AST_LABEL) break;
            j++;
        }
        if (j >= n) break;
        Node *succ = array_get_byindex(stmts, j);
        if (succ && succ->ast_type == AST_JUMP) {
            int target = succ->label;
            for (int k = i; k < j; k++) {
                Node *l = array_get_byindex(stmts, k);
                if (!l || l->ast_type != AST_LABEL) continue;
                if (l->label == target) continue;   /* self-trampoline */
                lbl_entry *e = lbl_intern(t, l->label);
                e->alias = target;
            }
        }
        i = j - 1;   /* outer for++ moves past last consumed label */
    }
}

static void thread_find_trampolines(Node *node, lbl_table *t);

static void tft_visit(const AstSlot *slot, void *ctx)
{
    Node *n = ast_slot_get(slot);
    if (n) thread_find_trampolines(n, (lbl_table *)ctx);
}

static void thread_find_trampolines(Node *node, lbl_table *t)
{
    if (!node) return;
    if (node->ast_type == AST_COMPOUND_STMT)
        thread_find_trampolines_compound(node->stmts, t);
    ast_for_each_child(node, tft_visit, t);
}

/* Resolve alias chains. A label aliases through any number of
   trampolines until a non-aliased label or a cycle is reached. */
static int resolve_alias(lbl_table *t, int label, int depth)
{
    if (depth > 32) return label;  /* cycle guard */
    lbl_entry *e = lbl_find(t, label);
    if (!e || e->alias < 0 || e->alias == label) return label;
    int dest = resolve_alias(t, e->alias, depth + 1);
    e->alias = dest;
    return dest;
}

static void thread_resolve_all_aliases(lbl_table *t)
{
    for (int i = 0; i < t->n; i++) {
        if (t->entries[i].alias >= 0)
            t->entries[i].alias = resolve_alias(t, t->entries[i].label, 0);
    }
}

static int thread_apply_aliases(Node *node, lbl_table *t);

typedef struct apply_ctx {
    lbl_table *t;
    int changed;
} apply_ctx;

static void taa_visit(const AstSlot *slot, void *ctx)
{
    apply_ctx *ac = (apply_ctx *)ctx;
    Node *n = ast_slot_get(slot);
    if (n && thread_apply_aliases(n, ac->t)) ac->changed = 1;
}

/* Apply alias-redirect to every AST_JUMP, AST_SWITCH_CASE.sw_label and
   AST_SWITCH.sw_default_label / sw_exit_label. Returns 1 if at least
   one redirect happened in this subtree. */
static int thread_apply_aliases(Node *node, lbl_table *t)
{
    if (!node) return 0;
    int changed = 0;
    switch (node->ast_type) {
    case AST_JUMP: {
        lbl_entry *e = lbl_find(t, node->label);
        if (e && e->alias >= 0 && e->alias != node->label) {
            node->label = e->alias;
            changed = 1;
        }
        break;
    }
    case AST_SWITCH_CASE: {
        lbl_entry *e = lbl_find(t, node->sw_label);
        if (e && e->alias >= 0 && e->alias != node->sw_label) {
            node->sw_label = e->alias;
            changed = 1;
        }
        break;
    }
    case AST_SWITCH: {
        if (node->sw_default_label) {
            lbl_entry *e = lbl_find(t, node->sw_default_label);
            if (e && e->alias >= 0 && e->alias != node->sw_default_label) {
                node->sw_default_label = e->alias;
                changed = 1;
            }
        }
        if (node->sw_exit_label) {
            lbl_entry *e = lbl_find(t, node->sw_exit_label);
            if (e && e->alias >= 0 && e->alias != node->sw_exit_label) {
                node->sw_exit_label = e->alias;
                changed = 1;
            }
        }
        break;
    }
    default:
        break;
    }
    apply_ctx ac = { t, 0 };
    ast_for_each_child(node, taa_visit, &ac);
    return changed | ac.changed;
}

/* Locate the effective last live statement reachable through any number
   of trailing nested compounds — sccz80 builds `continue;` and `break;`
   as a one-element AST_COMPOUND_STMT around the goto, so the JUMP is
   sometimes one level below the LABEL it precedes. */
typedef struct last_loc {
    array *stmts;     /* parent array, or NULL if the node is itself top */
    int    idx;       /* index in `stmts` */
    Node  *node;
} last_loc;

static last_loc effective_last(Node *n)
{
    last_loc r = { NULL, -1, n };
    while (n && n->ast_type == AST_COMPOUND_STMT) {
        int len = (int)array_len(n->stmts);
        Node *last = NULL;
        int last_idx = -1;
        for (int i = len - 1; i >= 0; i--) {
            Node *s = array_get_byindex(n->stmts, i);
            if (s) { last = s; last_idx = i; break; }
        }
        if (!last) return r;
        r.stmts = n->stmts;
        r.idx = last_idx;
        r.node = last;
        n = last;
    }
    return r;
}

/* Drop `goto L` immediately followed (skipping NULLs) by `LABEL L`,
   including the case where the goto is the last live element of a
   nested compound (continue/break/return scaffolding). */
static int thread_drop_jump_to_next_compound(array *stmts)
{
    int changed = 0;
    int n = (int)array_len(stmts);
    for (int i = 0; i < n; i++) {
        Node *s = array_get_byindex(stmts, i);
        if (!s) continue;
        last_loc ll = effective_last(s);
        if (!ll.node || ll.node->ast_type != AST_JUMP) continue;
        int j = next_live_idx(stmts, i + 1);
        if (j < 0) continue;
        Node *nx = array_get_byindex(stmts, j);
        if (nx && nx->ast_type == AST_LABEL && nx->label == ll.node->label) {
            if (ll.stmts) array_set_byindex(ll.stmts, ll.idx, NULL);
            else          array_set_byindex(stmts, i, NULL);
            changed = 1;
        }
    }
    return changed;
}

static int thread_drop_jump_to_next(Node *node);

static void tdjn_visit(const AstSlot *slot, void *ctx)
{
    int *changed = (int *)ctx;
    Node *n = ast_slot_get(slot);
    if (n && thread_drop_jump_to_next(n)) *changed = 1;
}

static int thread_drop_jump_to_next(Node *node)
{
    if (!node) return 0;
    int changed = 0;
    if (node->ast_type == AST_COMPOUND_STMT)
        changed |= thread_drop_jump_to_next_compound(node->stmts);
    ast_for_each_child(node, tdjn_visit, &changed);
    return changed;
}

static int thread_drop_unused_labels(Node *node, lbl_table *t);

typedef struct dul_ctx {
    lbl_table *t;
    int changed;
} dul_ctx;

static void tdul_visit(const AstSlot *slot, void *ctx)
{
    dul_ctx *dc = (dul_ctx *)ctx;
    Node *n = ast_slot_get(slot);
    if (n && thread_drop_unused_labels(n, dc->t)) dc->changed = 1;
}

/* NULL out every AST_LABEL whose use count is 0 in the current tree. */
static int thread_drop_unused_labels(Node *node, lbl_table *t)
{
    if (!node) return 0;
    int changed = 0;
    if (node->ast_type == AST_COMPOUND_STMT) {
        int n = (int)array_len(node->stmts);
        for (int i = 0; i < n; i++) {
            Node *s = array_get_byindex(node->stmts, i);
            if (s && s->ast_type == AST_LABEL) {
                lbl_entry *e = lbl_find(t, s->label);
                if (e && e->uses == 0) {
                    array_set_byindex(node->stmts, i, NULL);
                    changed = 1;
                }
            }
        }
    }
    dul_ctx dc = { t, 0 };
    ast_for_each_child(node, tdul_visit, &dc);
    return changed | dc.changed;
}

Node *ast_thread_jumps(Node *root)
{
    if (!root) return NULL;
    /* Iterate to fixed point, capped at a few rounds — each round can
       create new opportunities (a redirected jump may unmask a dead
       label, dropping which may unmask another trampoline). */
    for (int iter = 0; iter < 4; iter++) {
        lbl_table t;
        lbl_init(&t);
        thread_count_uses(root, &t);
        thread_find_trampolines(root, &t);
        thread_resolve_all_aliases(&t);
        int changed = 0;
        changed |= thread_apply_aliases(root, &t);
        /* Re-count after alias rewrite — old targets lost uses,
           new targets gained them. */
        for (int i = 0; i < t.n; i++) t.entries[i].uses = 0;
        thread_count_uses(root, &t);
        changed |= thread_drop_jump_to_next(root);
        /* Re-count after jump-to-next removal. */
        for (int i = 0; i < t.n; i++) t.entries[i].uses = 0;
        thread_count_uses(root, &t);
        changed |= thread_drop_unused_labels(root, &t);
        lbl_free(&t);
        if (!changed) break;
    }
    return root;
}

typedef struct sym_set {
    SYMBOL **items;
    int n, cap;
} sym_set;

static void sym_set_init(sym_set *s)  { s->items = NULL; s->n = 0; s->cap = 0; }
static void sym_set_free(sym_set *s)  { free(s->items); s->items = NULL; s->n = 0; s->cap = 0; }

static int sym_set_contains(sym_set *s, SYMBOL *sym)
{
    for (int i = 0; i < s->n; i++) if (s->items[i] == sym) return 1;
    return 0;
}

static void sym_set_add(sym_set *s, SYMBOL *sym)
{
    if (!sym || sym_set_contains(s, sym)) return;
    if (s->n == s->cap) {
        s->cap = s->cap ? s->cap * 2 : 4;
        s->items = realloc(s->items, sizeof(SYMBOL *) * s->cap);
    }
    s->items[s->n++] = sym;
}

static void sym_set_remove(sym_set *s, SYMBOL *sym)
{
    if (!sym) return;
    int w = 0;
    for (int i = 0; i < s->n; i++) {
        if (s->items[i] == sym) continue;
        if (w != i) s->items[w] = s->items[i];
        w++;
    }
    s->n = w;
}


/* ----- What a write can reach (shared by CSE / synthesis / LICM) ------
 *
 * All three passes hold a belief about a value and clear it on a
 * REDEFINITION of the named symbol. Two writes redefine nothing by name
 * and so cleared nothing:
 *
 *   - a call, which can write any local whose address escaped to it, and
 *   - an INDIRECT store, `*p = v`, which can write whatever p points at.
 *
 * adr/0082 is the same hole in `ir_opt_const_fold`. The facts here are
 * function-wide and deliberately blunt: the address-taken set is collected
 * once per function, and a region holding either kind of write refuses any
 * candidate that reads a global or an escaped local. Precision would mean
 * enumerating what each pointer can point at, and getting that list wrong
 * is a silent wrong answer.
 */

/* Every local whose address is taken ANYWHERE in the function — an escape
   that happened in an earlier statement still aliases this one. Filled at
   ast_opt_run entry, freed at exit. */
static sym_set aopt_escaped;

static void aopt_collect_escaped(Node *n);

static void aopt_escaped_visit(const AstSlot *slot, void *ctx)
{
    (void)ctx;
    Node *n = ast_slot_get(slot);
    if (n) aopt_collect_escaped(n);
}

static void aopt_collect_escaped(Node *n)
{
    if (!n) return;
    if ((n->ast_type == OP_ADDR || n->ast_type == AST_ADDR)
        && n->operand && n->operand->ast_type == AST_LOCAL_VAR
        && n->operand->sym)
        sym_set_add(&aopt_escaped, n->operand->sym);
    ast_for_each_child(n, aopt_escaped_visit, NULL);
}

static int aopt_sym_aliased(SYMBOL *sym)
{
    if (!sym) return 0;
    /* An array or struct is reachable through any computed index or member
       address (`arr[i] = v`, `&arr[1]`, an array name passed as a pointer),
       none of which is a `&local` in the tree. */
    if (sym->ctype && (sym->ctype->kind == KIND_ARRAY
                       || sym->ctype->kind == KIND_STRUCT))
        return 1;
    return sym_set_contains(&aopt_escaped, sym);
}

/* A bare `(gv=g)` / `(lv=a)` node is an ADDRESS, and no store can change an
   address. What a store can change is what a DEREF of one reads. So a
   candidate is at risk from an opaque write only if it dereferences
   something other than a non-escaped local's own lvalue: a global's value,
   an escaped local's value, or anything through a pointer. */
static int aopt_reads_aliased_mem(Node *e);

static void aopt_ram_visit(const AstSlot *slot, void *ctx)
{
    int *found = (int *)ctx;
    if (*found) return;
    Node *n = ast_slot_get(slot);
    if (n && aopt_reads_aliased_mem(n)) *found = 1;
}

static int aopt_reads_aliased_mem(Node *e)
{
    if (!e) return 0;
    if (e->ast_type == OP_DEREF || e->ast_type == AST_DEREF) {
        Node *o = e->operand;
        int own_local = o && o->ast_type == AST_LOCAL_VAR
                          && !aopt_sym_aliased(o->sym);
        if (!own_local) return 1;
        return 0;                       /* an unaliased local's own value */
    }
    int found = 0;
    ast_for_each_child(e, aopt_ram_visit, &found);
    return found;
}

static int aopt_has_indirect_write(Node *n);

static void aopt_indirect_visit(const AstSlot *slot, void *ctx)
{
    int *found = (int *)ctx;
    if (*found) return;
    Node *n = ast_slot_get(slot);
    if (n && aopt_has_indirect_write(n)) *found = 1;
}

/* The destination of a write NAMES a symbol only in these spellings:

     a = v       (= (lv=a) v)                  OP_ASSIGN's left is an ADDRESS
     a += v      (+= (deref (lv=a)) v)         a compound's left is an LVALUE
     a++         (++ (deref (lv=a)))

   Anything else — `*p = v`, `q[i] = v`, `s->f = v` — writes through a
   computed address and can land on a global or an escaped local. */
static int aopt_write_is_indirect(Node *lhs, int addr_form)
{
    if (!lhs) return 0;
    if (lhs->ast_type == AST_LOCAL_VAR || lhs->ast_type == AST_GLOBAL_VAR)
        return 0;
    if (!addr_form && lhs->ast_type == OP_DEREF && lhs->operand
        && (lhs->operand->ast_type == AST_LOCAL_VAR
            || lhs->operand->ast_type == AST_GLOBAL_VAR))
        return 0;
    return 1;
}

/* True if the subtree writes through a computed address anywhere. */
static int aopt_has_indirect_write(Node *n)
{
    if (!n) return 0;
    switch (n->ast_type) {
    case OP_ASSIGN:
        if (aopt_write_is_indirect(n->left, 1)) return 1;
        break;
    case OP_AADD: case OP_ASUB: case OP_AMULT:
    case OP_ADIV: case OP_AMOD:
    case OP_AAND: case OP_AOR:  case OP_AXOR:
    case OP_ASSHR: case OP_ASSHL:
        if (aopt_write_is_indirect(n->left, 0)) return 1;
        break;
    case OP_PRE_INC: case OP_POST_INC:
    case OP_PRE_DEC: case OP_POST_DEC:
        /* A step's operand is the ADDRESS of the object: `(*p)++` is
           `(deref (lv=p))`, a write through p. */
        if (aopt_write_is_indirect(n->operand, 1)) return 1;
        break;
    default:
        break;
    }
    int found = 0;
    ast_for_each_child(n, aopt_indirect_visit, &found);
    return found;
}

/* ----- Common subexpression elimination via value numbering ---------- */

/*
 * Conservative within-basic-block CSE that piggy-backs on locals the
 * user has already declared. When `int b = expr;` is parsed, we record
 * (expr → b). A later occurrence of an SEF expression equal to `expr`
 * is replaced with `OP_DEREF(LOCAL_VAR b)` — no synthesized symbol,
 * no stack-allocation surgery, no parser state mutation. Same for
 * `b = expr;` (top-level assignment to a simple local).
 *
 * Invalidations are conservative:
 *   - assignment / pre/post-step / address-of of a local: drop env
 *     entries whose recorded expr mentions that local.
 *   - function call / inline asm anywhere in a stmt: clear env (could
 *     write through pointers, modify globals, etc.).
 *   - if / ternary / switch / loop / label: clear env (we do not
 *     reason across alternative paths).
 *
 * Eligibility for *being recorded*: SEF AND "interesting" — must
 * contain at least one binary op or compound deref. Pure
 * `OP_DEREF(LOCAL_VAR)` etc. are not worth a CSE entry (they would
 * substitute one read with another read of the same width).
 */

typedef struct cse_entry {
    Node   *expr;
    SYMBOL *sym;
} cse_entry;

typedef struct cse_env {
    cse_entry *entries;
    int n, cap;
} cse_env;

#define CSE_MAX_ENTRIES 32

static void cse_env_init(cse_env *e)  { e->entries = NULL; e->n = 0; e->cap = 0; }
static void cse_env_free(cse_env *e)  { free(e->entries); e->entries = NULL; e->n = 0; e->cap = 0; }
static void cse_env_clear(cse_env *e) { e->n = 0; }

static void cse_env_clone(cse_env *dst, const cse_env *src)
{
    dst->n = src->n;
    dst->cap = src->n;
    dst->entries = src->n ? malloc(sizeof(cse_entry) * src->n) : NULL;
    if (src->n) memcpy(dst->entries, src->entries, sizeof(cse_entry) * src->n);
}

/* Bit width of an integer or pointer type, 0 for anything else. */
static int cse_type_bits(const Type *t)
{
    if (!t) return 0;
    switch (t->kind) {
    case KIND_CHAR:     return 8;
    case KIND_INT: case KIND_SHORT: case KIND_PTR: return 16;
    case KIND_LONG:     return 32;
    case KIND_LONGLONG: return 64;
    default:            return 0;
    }
}

/* A binding `expr -> sym` replaces a later occurrence of expr with a read of
   sym, so sym must hold expr's whole value: `x = E` into an unsigned char
   truncates E, and the next E must not become x. */
static int cse_binding_fits(const SYMBOL *sym, const Node *expr)
{
    const Type *st = sym ? sym->ctype : NULL, *et = expr ? expr->type : NULL;
    if (!st || !et) return 0;
    int sb = cse_type_bits(st), eb = cse_type_bits(et);
    if (!sb || !eb) return st->kind == et->kind;
    if (sb == eb) return st->isunsigned == et->isunsigned;
    return sb > eb && et->isunsigned;
}

static void cse_env_add(cse_env *e, Node *expr, SYMBOL *sym)
{
    if (e->n >= CSE_MAX_ENTRIES) {
        /* Drop the oldest. The locality assumption is that recent
           bindings are the most likely to be reused. */
        memmove(e->entries, e->entries + 1, sizeof(cse_entry) * (e->n - 1));
        e->n--;
    }
    if (e->n == e->cap) {
        e->cap = e->cap ? e->cap * 2 : 4;
        e->entries = realloc(e->entries, sizeof(cse_entry) * e->cap);
    }
    e->entries[e->n].expr = expr;
    e->entries[e->n].sym  = sym;
    e->n++;
}

static SYMBOL *cse_env_lookup(cse_env *e, Node *expr)
{
    for (int i = 0; i < e->n; i++) {
        if (nodes_equivalent(e->entries[i].expr, expr)) return e->entries[i].sym;
    }
    return NULL;
}

typedef struct mentions_ctx {
    SYMBOL *sym;
    int found;
} mentions_ctx;

static int subtree_mentions(Node *n, SYMBOL *sym);

static void mentions_visit(const AstSlot *slot, void *ctx)
{
    mentions_ctx *mc = (mentions_ctx *)ctx;
    if (mc->found) return;
    Node *n = ast_slot_get(slot);
    if (n && subtree_mentions(n, mc->sym)) mc->found = 1;
}

/* True if `n` mentions sym anywhere in its subtree. */
static int subtree_mentions(Node *n, SYMBOL *sym)
{
    if (!n) return 0;
    if ((n->ast_type == AST_LOCAL_VAR || n->ast_type == AST_GLOBAL_VAR)
        && n->sym == sym)
        return 1;
    mentions_ctx mc = { sym, 0 };
    ast_for_each_child(n, mentions_visit, &mc);
    return mc.found;
}

static void cse_env_invalidate_sym(cse_env *e, SYMBOL *sym)
{
    int w = 0;
    for (int i = 0; i < e->n; i++) {
        if (subtree_mentions(e->entries[i].expr, sym)) continue;
        if (e->entries[i].sym == sym) continue;     /* drop self-binding too */
        if (w != i) e->entries[w] = e->entries[i];
        w++;
    }
    e->n = w;
}

/* Drop exactly what a store through a computed address can have changed:
   an entry whose expression reads a global or an address-escaped local, and
   an entry BOUND to such a symbol (its value lives in memory the store may
   have reached). Everything else — an expression over locals whose address
   is never taken — is provably unaliased and survives. */
static void cse_env_invalidate_aliased(cse_env *e)
{
    int w = 0;
    for (int i = 0; i < e->n; i++) {
        SYMBOL *bound = e->entries[i].sym;
        int drop = aopt_reads_aliased_mem(e->entries[i].expr)
                || (bound && (bound->storage != STKLOC || aopt_sym_aliased(bound)));
        if (drop) continue;
        if (w != i) e->entries[w] = e->entries[i];
        w++;
    }
    e->n = w;
}

/* A direct write to `sym` redefines it by name, but a pointer may read the
   same memory: when sym is a global or an address-escaped local, entries that
   read through a pointer go too. */
static void cse_env_invalidate_written(cse_env *e, SYMBOL *sym)
{
    cse_env_invalidate_sym(e, sym);
    if (sym && (sym->storage != STKLOC || aopt_sym_aliased(sym)))
        cse_env_invalidate_aliased(e);
}

/* "Interesting" enough to record. SEF is checked separately. */
/* A candidate becomes a synthesized local (cse_make_stub_sym /
   make_licm_stub_sym), so its type must be storable in one. `(void)x` is an
   OP_CAST, interesting by shape, but ir_build rejects a void AST_DECL. Both
   collectors then walk into the operand and hoist that instead. A NULL type
   is left alone — the stub makers default it to int. */
static int type_is_stub_storable(Node *n)
{
    if (!n || !n->type) return 1;
    switch (n->type->kind) {
    case KIND_NONE: case KIND_VOID: case KIND_FUNC: case KIND_ELLIPSES:
        return 0;
    default:
        return 1;
    }
}

static int is_cse_interesting(Node *n)
{
    if (!n) return 0;
    if (!type_is_stub_storable(n)) return 0;
    switch (n->ast_type) {
    case AST_LITERAL:
    case AST_STR_LIT:
    case AST_LOCAL_VAR:
    case AST_GLOBAL_VAR:
        return 0;
    case OP_DEREF: case AST_DEREF:
        /* Only worth it if the deref target is non-trivial (array index,
           pointer arithmetic). Plain OP_DEREF(LOCAL_VAR) is just a
           load — no win from CSE'ing it. */
        if (n->operand && (n->operand->ast_type == AST_LOCAL_VAR
                        || n->operand->ast_type == AST_GLOBAL_VAR))
            return 0;
        return 1;
    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV: case OP_MOD:
    case OP_AND: case OP_OR:  case OP_XOR:
    case OP_EQ:  case OP_NE:
    case OP_LT:  case OP_LE: case OP_GT: case OP_GE:
    case OP_SSHR: case OP_SSHL: case OP_USHR: case OP_USHL:
    case OP_OROR: case OP_ANDAND:
    case OP_NEG: case OP_COMP: case OP_LNEG:
    case OP_CAST:
        return 1;
    default:
        return 0;
    }
}

/* #261: rough z80 cycle cost estimate for an AST subtree, used by
   cse-synth's hoist gate. Each op is annotated with a representative
   plain-z80 cycle count for "load operand(s), apply op, leave result
   in HL/DE:HL". Numbers are deliberately conservative ballpark figures
   — the comparison only needs to be DIRECTIONALLY correct (cheap-load
   gets a low number, expensive-helper gets a high number).
   The cost is symmetric across cpus that don't have native sp+d (z80,
   8080, 8085, gbz80) where the regression hurts most; on Rabbit/KC160/
   ez80 the load cost is lower but so is the recompute, and the cost
   model's comparison is still in the right direction. */
static int cse_est_cost(Node *n)
{
    if (!n) return 0;
    switch (n->ast_type) {
    case AST_LITERAL:    return 7;
    case AST_STR_LIT:    return 7;
    case AST_LOCAL_VAR:  return 30;
    case AST_GLOBAL_VAR: return 25;
    case OP_DEREF: case AST_DEREF:
        return 50 + cse_est_cost(n->operand);
    case OP_ADDR: case AST_ADDR:
        return 11 + cse_est_cost(n->operand);
    case OP_NEG: case OP_COMP: case OP_LNEG:
        return 11 + cse_est_cost(n->operand);
    case OP_CAST:
        return 5 + cse_est_cost(n->operand);
    case OP_ADD: case OP_SUB:
        return 15 + cse_est_cost(n->left) + cse_est_cost(n->right);
    case OP_AND: case OP_OR: case OP_XOR:
        return 60 + cse_est_cost(n->left) + cse_est_cost(n->right);
    case OP_MULT:
        return 200 + cse_est_cost(n->left) + cse_est_cost(n->right);
    case OP_DIV: case OP_MOD:
        return 400 + cse_est_cost(n->left) + cse_est_cost(n->right);
    case OP_SSHL: case OP_USHL: case OP_SSHR: case OP_USHR: {
        int base = 100;
        if (n->right && n->right->ast_type == AST_LITERAL) {
            /* Reachable when constant folding is off: a count of
               INT_MIN must not be negated as a signed int. */
            int64_t raw = node_int_value(n->right);
            uint64_t amt = raw < 0 ? (0ull - (uint64_t)raw) : (uint64_t)raw;
            if (amt > 16) amt = 16;
            base = 12 + 5 * (int)amt;
        }
        return base + cse_est_cost(n->left);
    }
    case OP_EQ: case OP_NE: case OP_LT: case OP_LE: case OP_GT: case OP_GE:
        return 30 + cse_est_cost(n->left) + cse_est_cost(n->right);
    case OP_OROR: case OP_ANDAND:
        return 25 + cse_est_cost(n->left) + cse_est_cost(n->right);
    case AST_FUNC_CALL: case AST_FUNCPTR_CALL:
        return 500;
    default:
        return 20;
    }
}

/* Costs for hoisting a candidate into a `1cse_<N>` synth temp:
   store_cost is one store at hoist point; load_cost is per use site.
   Both are conservative averages for sp-relative temps that often
   live deep in the frame (cse-synth's always_interferes=1 forces
   them out of sp+0/sp+2). If recompute_total > hoist_total the
   hoist is profitable; otherwise the temp's load+pressure cost
   exceeds what we save by not recomputing. */
#define CSE_STORE_COST 35
#define CSE_LOAD_COST  55

static int cse_hoist_profitable(Node *cand, int count)
{
    if (count < 2) return 0;
    int c = cse_est_cost(cand);
    int recompute = c * count;
    int hoist     = c + CSE_STORE_COST + count * CSE_LOAD_COST;
    return (recompute - hoist) > 0;
}

static Node *cse_make_lv_deref(SYMBOL *sym, Type *type)
{
    Node *lv = calloc(1, sizeof(Node));
    lv->ast_type = AST_LOCAL_VAR;
    lv->sym = sym;
    /* The lv carries the sym's actual storage type (which may have been
       decayed by make_licm_stub_sym from array → pointer). The outer
       deref keeps the original expression type so parent nodes see the
       same shape they did before substitution. For non-decayed cases
       (CSE), sym->ctype == type and the two coincide. */
    lv->type = sym->ctype ? sym->ctype : type;
    Node *deref = calloc(1, sizeof(Node));
    deref->ast_type = OP_DEREF;
    deref->operand = lv;
    deref->type = type;
    return deref;
}

/* Forward decl for the recursive walker. */
static Node *cse_walk(Node *node, cse_env *env, int *had_break);

/* Try to substitute `node` with a lookup hit. Returns the replacement
   or NULL. Does not mutate `node`. */
static Node *cse_try_substitute(Node *node, cse_env *env)
{
    if (!node) return NULL;
    if (!is_cse_interesting(node)) return NULL;
    if (!is_side_effect_free(node)) return NULL;
    SYMBOL *sym = cse_env_lookup(env, node);
    if (!sym) return NULL;
    return cse_make_lv_deref(sym, node->type);
}

/* Walk an LHS for purposes of CSE invalidation. Returns the modified
   LHS (CSE substitution may apply within sub-lvalue expressions like
   `arr[expr]`). Sets `*lhs_local` to the SYMBOL of a top-level local
   lvalue (for `OP_DEREF(LOCAL_VAR sym)`), or NULL if the lvalue is
   compound (array index, pointer deref) and we should treat it as
   "unknown — clear env"). */
/* What the destination of a write NAMES depends on which operator owns it,
   and the two spellings collide on OP_DEREF(LV x):

     a = 5;      (= (lv=a) 5)                   OP_ASSIGN's left is an ADDRESS
     *p = 5;     (= (deref (lv=p)) 5)           ...so one deref is INDIRECT
     a += 5;     (+= (deref (lv=a)) 5)          a compound's left is an LVALUE
     *p += 5;    (+= (deref (deref (lv=p))) 5)  ...so one deref is DIRECT

   `addr_form` is 1 for OP_ASSIGN and 0 for the compound ops. Reading
   OP_DEREF(LV p) under OP_ASSIGN as "a write of p" was wrong in both
   directions: it invalidated p, which the store does not touch, and it left
   every entry reading what p POINTS AT — a local whose address escaped there
   — believed. Worse, the caller then RECORDED the stored expression against
   p, so `*p = a + x; t = a + x;` handed t the POINTER. Same family as
   adr/0082: a belief that only a redefinition clears. */
static Node *cse_walk_lvalue(Node *lhs, cse_env *env, SYMBOL **lhs_local,
                             int *unknown, int addr_form, int *indirect)
{
    *lhs_local = NULL;
    *unknown = 0;
    if (indirect) *indirect = 0;
    if (!lhs) return lhs;
    /* A bare var is the destination itself under either spelling. */
    if (lhs->ast_type == AST_LOCAL_VAR || lhs->ast_type == AST_GLOBAL_VAR) {
        *lhs_local = lhs->sym;
        return lhs;
    }
    if (!addr_form
        && lhs->ast_type == OP_DEREF
        && lhs->operand && (lhs->operand->ast_type == AST_LOCAL_VAR
                            || lhs->operand->ast_type == AST_GLOBAL_VAR)) {
        *lhs_local = lhs->operand->sym;
        return lhs;
    }
    /* A call as an lvalue base (e.g. `*foo()`-shaped targets the frontend
       leaves as a bare call here). Its union stores `args` (an array*) in the
       `left` slot and `callee` in `right`, so the generic left/right/operand
       walk below would deref an array struct as a Node* and read off its end.
       Walk it with the full cse_walk (which dispatches on ast_type and iterates
       args correctly), then treat the destination as opaque. */
    if (lhs->ast_type == AST_FUNC_CALL || lhs->ast_type == AST_FUNCPTR_CALL
        || lhs->ast_type == AST_COMPOUND_STMT) {   /* `*(a, p) = v`: `stmts` is an array too */
        int dummy_hb = 0;
        lhs = cse_walk(lhs, env, &dummy_hb);
        *unknown = 1;
        return lhs;
    }
    /* Defensive: if some earlier pass corrupted the LHS into a leaf
       form (literal etc.), don't crash trying to walk it as a binary
       expression — the union overlap would deref bit patterns. Just
       clear the env and bail. */
    switch (lhs->ast_type) {
    case AST_LITERAL: case AST_STR_LIT: case AST_LABEL: case AST_JUMP:
    case AST_UNDECL: case AST_INIT_STATIC: case AST_ASM:
        *unknown = 1;
        return lhs;
    default: break;
    }
    /* A store through a computed address — `*p = v`, `q[i] = v`, `s->f = v`.
       Walk it for substitution, then tell the caller it reached memory: the
       aliased half of the env goes, the unaliased half stays. */
    int dummy = 0;
    if (lhs->left)    lhs->left    = cse_walk(lhs->left, env, &dummy);
    if (lhs->right)   lhs->right   = cse_walk(lhs->right, env, &dummy);
    if (lhs->operand) lhs->operand = cse_walk(lhs->operand, env, &dummy);
    if (indirect) *indirect = 1;
    else          *unknown  = 1;
    return lhs;
}

static Node *cse_walk(Node *node, cse_env *env, int *had_break)
{
    if (!node) return NULL;

    /* Pre-substitution: largest match first. */
    Node *sub = cse_try_substitute(node, env);
    if (sub) return sub;

    switch (node->ast_type) {
    case AST_LITERAL:
    case AST_STR_LIT:
    case AST_LOCAL_VAR:
    case AST_GLOBAL_VAR:
    case AST_JUMP:
    case AST_UNDECL:
    case AST_INIT_STATIC:
        return node;

    case AST_LABEL:
        /* See note in prop_walk: label targets can join state from
           multiple incoming edges, including back-jumps. Clear. */
        cse_env_clear(env);
        return node;

    case AST_ASM:
    case AST_PREBUILT:
        cse_env_clear(env);
        return node;

    case AST_FUNC_CALL:
    case AST_FUNCPTR_CALL:
        if (node->args) {
            for (int i = 0; i < (int)array_len(node->args); i++) {
                Node *a = array_get_byindex(node->args, i);
                Node *r = cse_walk(a, env, had_break);
                if (r != a) array_set_byindex(node->args, i, r);
            }
        }
        if (node->callee) node->callee = cse_walk(node->callee, env, had_break);
        cse_env_clear(env);
        return node;

    case AST_RETURN:
        if (node->retval) node->retval = cse_walk(node->retval, env, had_break);
        return node;

    case AST_COMPOUND_STMT: {
        if (!node->stmts)
            return node;
        int n = (int)array_len(node->stmts);
        for (int i = 0; i < n; i++) {
            Node *s = array_get_byindex(node->stmts, i);
            Node *r = cse_walk(s, env, had_break);
            if (r != s) array_set_byindex(node->stmts, i, r);
        }
        return node;
    }

    case AST_INIT_LIST:
        if (!node->stmts)
            return node;
        for (int i = 0; i < (int)array_len(node->stmts); i++) {
            Node *e = array_get_byindex(node->stmts, i);
            Node *r = cse_walk(e, env, had_break);
            if (r != e) array_set_byindex(node->stmts, i, r);
        }
        return node;

    case AST_IF:
    case AST_TERNARY: {
        if (node->cond) node->cond = cse_walk(node->cond, env, had_break);
        cse_env then_env, else_env;
        cse_env_clone(&then_env, env);
        cse_env_clone(&else_env, env);
        if (node->then) node->then = cse_walk(node->then, &then_env, had_break);
        if (node->els)  node->els  = cse_walk(node->els,  &else_env, had_break);
        cse_env_free(&then_env);
        cse_env_free(&else_env);
        cse_env_clear(env);
        return node;
    }

    case AST_SWITCH: {
        if (node->sw_expr) node->sw_expr = cse_walk(node->sw_expr, env, had_break);
        if (node->sw_body) {
            cse_env body_env;
            cse_env_clone(&body_env, env);
            node->sw_body = cse_walk(node->sw_body, &body_env, had_break);
            cse_env_free(&body_env);
        }
        cse_env_clear(env);
        return node;
    }

    case AST_SWITCH_CASE:
        if (node->sw_value) node->sw_value = cse_walk(node->sw_value, env, had_break);
        return node;

    case AST_DECL: {
        /* Walk the initializer so substitutions within it apply. Then,
           if it's interesting+SEF, record (init, decl_sym). */
        if (node->declvar) node->declvar = cse_walk(node->declvar, env, had_break);
        if (node->sym && node->declvar
            && is_cse_interesting(node->declvar)
            && is_side_effect_free(node->declvar)
            && (!node->sym->ctype || !node->sym->ctype->isvolatile)
            && cse_binding_fits(node->sym, node->declvar)) {
            cse_env_add(env, node->declvar, node->sym);
        }
        return node;
    }

    case AST_CRITICAL:
        if (node->operand) node->operand = cse_walk(node->operand, env, had_break);
        cse_env_clear(env);   /* di/ei wrapper — opaque */
        return node;

    case OP_ADDR: case AST_ADDR:
        if (node->operand && node->operand->ast_type == AST_LOCAL_VAR
            && node->operand->sym) {
            cse_env_invalidate_sym(env, node->operand->sym);
        }
        if (node->operand) node->operand = cse_walk(node->operand, env, had_break);
        return node;

    case OP_PRE_INC: case OP_POST_INC: case OP_PRE_DEC: case OP_POST_DEC:
        if (node->operand) node->operand = cse_walk(node->operand, env, had_break);
        if (node->operand && node->operand->ast_type == OP_DEREF
            && node->operand->operand
            && node->operand->operand->ast_type == AST_LOCAL_VAR
            && node->operand->operand->sym) {
            /* `(*p)++` writes through p: whatever p reaches changes. */
            cse_env_invalidate_written(env, node->operand->operand->sym);
            cse_env_invalidate_aliased(env);
        } else if (node->operand && node->operand->ast_type == AST_LOCAL_VAR
                   && node->operand->sym) {
            cse_env_invalidate_written(env, node->operand->sym);
        } else {
            cse_env_clear(env);   /* unknown — bail */
        }
        return node;

    case OP_DEREF: case AST_DEREF:
    case OP_NEG: case OP_COMP: case OP_LNEG:
    case OP_CAST: case OP_SIZEOF:
        if (node->operand) node->operand = cse_walk(node->operand, env, had_break);
        /* Post-substitution: children may have changed shape so a
           larger match could now hit. */
        sub = cse_try_substitute(node, env);
        if (sub) return sub;
        return node;

    case OP_ASSIGN: {
        /* Walk RHS first so it sees the OLD env; then walk LHS and
           apply invalidation. Recording the new (RHS, lhs_sym) binding
           comes last. */
        if (node->right) node->right = cse_walk(node->right, env, had_break);
        SYMBOL *lhs_sym = NULL;
        int unknown = 0, indirect = 0;
        if (node->left) node->left = cse_walk_lvalue(node->left, env, &lhs_sym,
                                                     &unknown, 1, &indirect);
        if (indirect) {
            cse_env_invalidate_aliased(env);
        } else if (unknown) {
            cse_env_clear(env);
        } else if (lhs_sym) {
            cse_env_invalidate_written(env, lhs_sym);
            /* Record only when the destination is a local: the substitution
               (cse_make_lv_deref) reads the recorded sym back as an
               AST_LOCAL_VAR. A global destination would be re-read as a
               bogus "unknown local" and abort the build, so globals are
               invalidated above but never recorded (as the comment in
               cse_walk_lvalue notes). */
            /* A pointer read in the right side may reach the very variable
               being stored (`a = *p ^ x` with p == &a): the write changes
               the value the binding names. */
            int self_aliased = (lhs_sym->storage != STKLOC
                                || aopt_sym_aliased(lhs_sym))
                            && node->right && aopt_reads_aliased_mem(node->right);
            if (node->right
                && is_cse_interesting(node->right)
                && is_side_effect_free(node->right)
                && lhs_sym->ctype && !lhs_sym->ctype->isvolatile
                && node->left->ast_type != AST_GLOBAL_VAR
                && !self_aliased
                && !subtree_mentions(node->right, lhs_sym)
                && cse_binding_fits(lhs_sym, node->right)) {
                cse_env_add(env, node->right, lhs_sym);
            }
        }
        return node;
    }

    case OP_AADD: case OP_ASUB: case OP_AMULT:
    case OP_ADIV: case OP_AMOD:
    case OP_AAND: case OP_AOR:  case OP_AXOR:
    case OP_ASSHR: case OP_ASSHL: {
        if (node->right) node->right = cse_walk(node->right, env, had_break);
        SYMBOL *lhs_sym = NULL;
        int unknown = 0;
        if (node->left) node->left = cse_walk_lvalue(node->left, env, &lhs_sym,
                                                     &unknown, 0, NULL);
        if (unknown)         cse_env_clear(env);
        else if (lhs_sym)    cse_env_invalidate_written(env, lhs_sym);
        return node;
    }

    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV: case OP_MOD:
    case OP_AND: case OP_OR:  case OP_XOR:
    case OP_EQ:  case OP_NE:
    case OP_LT:  case OP_LE: case OP_GT: case OP_GE:
    case OP_SSHR: case OP_SSHL: case OP_USHR: case OP_USHL:
    case OP_OROR: case OP_ANDAND:
        if (node->left)  node->left  = cse_walk(node->left, env, had_break);
        if (node->right) node->right = cse_walk(node->right, env, had_break);
        sub = cse_try_substitute(node, env);
        if (sub) return sub;
        return node;

    default:
        if (node->left)    node->left    = cse_walk(node->left, env, had_break);
        if (node->right)   node->right   = cse_walk(node->right, env, had_break);
        if (node->operand) node->operand = cse_walk(node->operand, env, had_break);
        return node;
    }
}

Node *ast_cse(Node *root)
{
    if (!root) return NULL;
    cse_env env;
    cse_env_init(&env);
    int dummy = 0;
    Node *r = cse_walk(root, &env, &dummy);
    cse_env_free(&env);
    return r;
}

/* ----- CSE temp synthesis (second-stage) ----------------------------- */

/*
 * Catches shared SEF subexpressions that have no existing binding in
 * the user's source. Per BB segment in a compound:
 *   1. Walk all stmts collecting every SEF "interesting" subtree.
 *   2. Cluster by structural equivalence. A cluster of size ≥2 is a
 *      synthesis candidate IF every var the expr reads is unmutated
 *      across the segment (calls/asm/labels/etc. already segment the
 *      BB boundary).
 *   3. Synthesize a stub SYMBOL `1cse_<n>`, deep-clone the canonical
 *      occurrence as the AST_DECL's initializer, insert the decl at
 *      segment start, replace every occurrence with `OP_DEREF(LV sym)`.
 *
 * Stub SYMBOL: not added to symtab/locptr. Print walker only reads
 * `sym->name`. Subsequent opt passes see it as a normal STKLOC sym;
 * codegen-from-AST (when it resumes) will need to walk synthesized
 * AST_DECLs and allocate stack space for them — at which point the
 * stub is upgraded to a real addloc-backed entry.
 */

static int cse_temp_seq = 0;

static SYMBOL *cse_make_stub_sym(Type *type)
{
    SYMBOL *s = calloc(1, sizeof(SYMBOL));
    /* Leading digit means the name can never collide with a C
       identifier — every name with a digit prefix is internal-only. */
    snprintf(s->name, sizeof(s->name), "1cse_%d", cse_temp_seq++);
    /* Decay arrays to pointers — the hoisted expression's "value" is
       the array's first-element address, which fits a 2-byte pointer
       slot. Storing it as KIND_ARRAY would ask the backend to allocate
       a full array temp (which neither IR build nor the walker can do
       for a synthesized local). Same rationale as make_licm_stub_sym. */
    if (type && type->kind == KIND_ARRAY && type->ptr) {
        type = make_pointer(type->ptr);
    }
    s->ident = ID_VARIABLE;
    s->type = type ? type->kind : KIND_INT;
    s->ctype = type;
    s->storage = STKLOC;
    return s;
}

/* Deep-clone an AST sub-tree. Used to give the synthesized AST_DECL its
   own copy of the canonical expr so subsequent replacement passes can
   safely rewrite the original occurrences without disturbing the decl. */
static Node *clone_subtree(Node *n)
{
    if (!n) return NULL;
    Node *c = calloc(1, sizeof(Node));
    *c = *n;   /* copy scalar/union fields verbatim */
    /* Recurse for the union variant in use. */
    switch (n->ast_type) {
    case AST_LITERAL:
    case AST_STR_LIT:
    case AST_LOCAL_VAR:
    case AST_GLOBAL_VAR:
    case AST_LABEL:
    case AST_JUMP:
    case AST_UNDECL:
    case AST_INIT_STATIC:
    case AST_ASM:
    case AST_PREBUILT:
        return c;
    case OP_NEG: case OP_COMP: case OP_LNEG:
    case OP_CAST: case OP_SIZEOF:
    case OP_DEREF: case AST_DEREF:
    case OP_ADDR:  case AST_ADDR:
        c->operand = clone_subtree(n->operand);
        return c;
    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV: case OP_MOD:
    case OP_AND: case OP_OR:  case OP_XOR:
    case OP_EQ:  case OP_NE:
    case OP_LT:  case OP_LE: case OP_GT: case OP_GE:
    case OP_SSHR: case OP_SSHL: case OP_USHR: case OP_USHL:
    case OP_OROR: case OP_ANDAND:
        c->left  = clone_subtree(n->left);
        c->right = clone_subtree(n->right);
        return c;
    default:
        /* Conservative: clone whatever's there. Caller only feeds us
           SEF interesting subtrees so we shouldn't see exotic kinds. */
        if (n->left)    c->left    = clone_subtree(n->left);
        if (n->right)   c->right   = clone_subtree(n->right);
        if (n->operand) c->operand = clone_subtree(n->operand);
        return c;
    }
}

typedef struct cse_replace_ctx {
    Node *target;
    SYMBOL *sym;
    Type *ttype;
} cse_replace_ctx;

static Node *cse_replace_walk(Node *node, Node *target, SYMBOL *sym, Type *ttype);

static void cse_replace_visit(const AstSlot *slot, void *ctx)
{
    cse_replace_ctx *rc = (cse_replace_ctx *)ctx;
    Node *n = ast_slot_get(slot);
    if (!n) return;
    Node *r = cse_replace_walk(n, rc->target, rc->sym, rc->ttype);
    if (r != n) ast_slot_set(slot, r);
}

/* Replace every subtree equivalent to `target` with `OP_DEREF(LV sym)`,
   in-place. Walks the SEF/binop tree shape. Does not descend into
   AST_DECL we just inserted (caller arranges the insertion point so
   the canonical occurrence's *clone* is in the decl, the originals
   remain in the body). */
static Node *cse_replace_walk(Node *node, Node *target, SYMBOL *sym, Type *ttype)
{
    if (!node) return NULL;
    if (is_side_effect_free(node) && nodes_equivalent(node, target)) {
        return cse_make_lv_deref(sym, ttype);
    }
    cse_replace_ctx rc = { target, sym, ttype };
    ast_for_each_child(node, cse_replace_visit, &rc);
    return node;
}

/* Collect every SEF interesting subtree at every nesting level. We
   need ALL levels (not just maximal): the cluster pass picks the one
   with the highest count, which is usually the smallest shared
   subtree. Maximal-only would miss `(x+1) + (x+1)` because the outer
   add is also SEF and would shadow the inner duplicates. */
static void collect_sef_subtrees(Node *node, array *bag)
{
    if (!node) return;
    if (is_cse_interesting(node) && is_side_effect_free(node)) {
        array_add(bag, node);
        /* keep recursing — children may also be SEF interesting and
           appear elsewhere in the tree. */
    }
    switch (node->ast_type) {
    case AST_LITERAL:
    case AST_STR_LIT:
    case AST_LOCAL_VAR:
    case AST_GLOBAL_VAR:
    case AST_LABEL:
    case AST_JUMP:
    case AST_UNDECL:
    case AST_INIT_STATIC:
    case AST_ASM:
    case AST_PREBUILT:
        return;
    case AST_FUNC_CALL:
    case AST_FUNCPTR_CALL:
        if (node->args)
            for (int i = 0; i < (int)array_len(node->args); i++)
                collect_sef_subtrees(array_get_byindex(node->args, i), bag);
        if (node->callee) collect_sef_subtrees(node->callee, bag);
        return;
    case AST_RETURN:
        collect_sef_subtrees(node->retval, bag);
        return;
    case AST_COMPOUND_STMT:
    case AST_INIT_LIST:
        if (node->stmts)
            for (int i = 0; i < (int)array_len(node->stmts); i++)
                collect_sef_subtrees(array_get_byindex(node->stmts, i), bag);
        return;
    case AST_IF:
    case AST_TERNARY:
        /* Only the (unconditional) cond feeds cross-occurrence synthesis. Do NOT
           descend into the mutually-exclusive then/els arms: hoisting a subexpr
           out of an arm to before the branch computes it on paths that don't use
           it AND extends its live range across the branch (→ spill / a frame).
           Repeats WITHIN one arm are still synthesised when synthesize_walk
           recurses into that arm's compound. */
        collect_sef_subtrees(node->cond, bag);
        /* A subexpression of an arm that the cond already evaluates costs
           nothing extra to hoist: the cond computes it on every path. */
        if (node->cond && (node->then || node->els)) {
            array *cb = array_init(NULL);
            array *ab = array_init(NULL);
            collect_sef_subtrees(node->cond, cb);
            if (node->then) collect_sef_subtrees(node->then, ab);
            if (node->els)  collect_sef_subtrees(node->els, ab);
            for (int i = 0; i < (int)array_len(ab); i++) {
                Node *a = array_get_byindex(ab, i);
                if (cse_type_bits(a->type) < 32) continue;
                for (int j = 0; j < (int)array_len(cb); j++)
                    if (nodes_equivalent(a, array_get_byindex(cb, j))) {
                        array_add(bag, a);
                        break;
                    }
            }
            array_free(cb);
            array_free(ab);
        }
        return;
    case AST_SWITCH:
        /* sw_expr only — not sw_body (the case arms are mutually exclusive; see
           the IF note above). This is the condition() pessimisation: a subexpr in
           2/16 arms was hoisted before the switch, computed on all 16 paths and
           slotted across the dispatch. */
        collect_sef_subtrees(node->sw_expr, bag);
        return;
    case AST_SWITCH_CASE:
        collect_sef_subtrees(node->sw_value, bag);
        return;
    case AST_DECL:
        collect_sef_subtrees(node->declvar, bag);
        return;
    case AST_CRITICAL:
        collect_sef_subtrees(node->operand, bag);
        return;
    case OP_ASSIGN:
        /* RHS only — LHS is the target of a write, not an rvalue use. */
        collect_sef_subtrees(node->right, bag);
        return;
    case OP_AADD: case OP_ASUB: case OP_AMULT:
    case OP_ADIV: case OP_AMOD:
    case OP_AAND: case OP_AOR:  case OP_AXOR:
    case OP_ASSHR: case OP_ASSHL:
        collect_sef_subtrees(node->right, bag);
        return;
    case OP_PRE_INC: case OP_POST_INC: case OP_PRE_DEC: case OP_POST_DEC:
        return;     /* operand is an lvalue being mutated */
    case OP_NEG: case OP_COMP: case OP_LNEG:
    case OP_DEREF: case AST_DEREF:
    case OP_ADDR:  case AST_ADDR:
    case OP_CAST: case OP_SIZEOF:
        collect_sef_subtrees(node->operand, bag);
        return;
    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV: case OP_MOD:
    case OP_AND: case OP_OR:  case OP_XOR:
    case OP_EQ:  case OP_NE:
    case OP_LT:  case OP_LE: case OP_GT: case OP_GE:
    case OP_SSHR: case OP_SSHL: case OP_USHR: case OP_USHL:
        collect_sef_subtrees(node->left, bag);
        collect_sef_subtrees(node->right, bag);
        return;
    case OP_OROR: case OP_ANDAND:
        /* The right operand runs only when the left one does not decide the
           result, so it is an arm, like an IF's: hoisting a subexpression out of
           it computes it on every path and keeps it live across the chain. A run
           of `n += (rc == K && p[i] == K && p[j] != K)` had all its p[j] loads
           hoisted to the top of the function and slotted (cmpbench). */
        collect_sef_subtrees(node->left, bag);
        if (opt_disabled("cse-synth-rhs"))
            collect_sef_subtrees(node->right, bag);
        return;
    default:
        return;
    }
}

static int stmt_has_call_or_asm(Node *stmt);

static void hca_visit(const AstSlot *slot, void *ctx)
{
    int *found = (int *)ctx;
    if (*found) return;
    Node *n = ast_slot_get(slot);
    if (n && stmt_has_call_or_asm(n)) *found = 1;
}

/* True if `stmt` contains an AST_FUNC_CALL or AST_FUNCPTR_CALL or
   AST_ASM anywhere in its subtree. */
static int stmt_has_call_or_asm(Node *stmt)
{
    if (!stmt) return 0;
    switch (stmt->ast_type) {
    case AST_FUNC_CALL:
    case AST_FUNCPTR_CALL:
    case AST_ASM:
    case AST_PREBUILT:
    case AST_CRITICAL:
        return 1;
    default: break;
    }
    int found = 0;
    ast_for_each_child(stmt, hca_visit, &found);
    return found;
}

/* Direct-mutation detector: returns 1 only if `stmt` directly writes
   to a sym mentioned by `cand` (assignment, compound assign, pre/post
   step, address-of). Calls are NOT auto-flagged here — caller decides
   whether call presence invalidates based on whether `cand` reads a
   global. */
static int stmt_directly_mutates_cand_sym(Node *stmt, Node *cand);

static int subtree_directly_mutates(Node *n, Node *cand)
{
    if (!n) return 0;
    /* Direct write target check. */
    if (n->ast_type == OP_ASSIGN
     || n->ast_type == OP_AADD || n->ast_type == OP_ASUB
     || n->ast_type == OP_AMULT|| n->ast_type == OP_ADIV
     || n->ast_type == OP_AMOD || n->ast_type == OP_AAND
     || n->ast_type == OP_AOR  || n->ast_type == OP_AXOR
     || n->ast_type == OP_ASSHR|| n->ast_type == OP_ASSHL) {
        SYMBOL *t = NULL;
        if (n->left) {
            if (n->left->ast_type == AST_LOCAL_VAR
             || n->left->ast_type == AST_GLOBAL_VAR) t = n->left->sym;
            else if (n->left->ast_type == OP_DEREF
                  && n->left->operand
                  && (n->left->operand->ast_type == AST_LOCAL_VAR
                   || n->left->operand->ast_type == AST_GLOBAL_VAR))
                t = n->left->operand->sym;
        }
        if (t && subtree_mentions(cand, t)) return 1;
        /* A pointer read in cand may reach t: writing an escaped local or a
           global by name changes what `*p` reads. */
        if (t && (t->storage != STKLOC || aopt_sym_aliased(t))
            && aopt_reads_aliased_mem(cand)) return 1;
    }
    if ((n->ast_type == OP_PRE_INC || n->ast_type == OP_POST_INC
      || n->ast_type == OP_PRE_DEC || n->ast_type == OP_POST_DEC)
        && n->operand) {
        Node *o = n->operand;
        SYMBOL *t = NULL;
        if (o->ast_type == AST_LOCAL_VAR || o->ast_type == AST_GLOBAL_VAR) t = o->sym;
        else if (o->ast_type == OP_DEREF && o->operand
              && (o->operand->ast_type == AST_LOCAL_VAR
               || o->operand->ast_type == AST_GLOBAL_VAR)) {
            t = o->operand->sym;
            /* a step through a pointer writes whatever the pointer reaches */
            if (aopt_reads_aliased_mem(cand)) return 1;
        }
        if (t && subtree_mentions(cand, t)) return 1;
        if (t && (t->storage != STKLOC || aopt_sym_aliased(t))
            && aopt_reads_aliased_mem(cand)) return 1;
    }
    /* Address-of a sym the cand mentions: escape, future calls could
       mutate it. Conservative skip. */
    if ((n->ast_type == OP_ADDR || n->ast_type == AST_ADDR)
        && n->operand && n->operand->ast_type == AST_LOCAL_VAR
        && subtree_mentions(cand, n->operand->sym)) {
        return 1;
    }
    return stmt_directly_mutates_cand_sym(n, cand);
}

typedef struct sdm_ctx {
    Node *cand;
    int found;
} sdm_ctx;

static void sdm_visit(const AstSlot *slot, void *ctx)
{
    sdm_ctx *sc = (sdm_ctx *)ctx;
    if (sc->found) return;
    Node *n = ast_slot_get(slot);
    if (n && subtree_directly_mutates(n, sc->cand)) sc->found = 1;
}

static int stmt_directly_mutates_cand_sym(Node *stmt, Node *cand)
{
    if (!stmt) return 0;
    /* Check the stmt node itself — AST_DECL with initializer is a write
       that subtree_directly_mutates would otherwise miss (the synthesize
       pass would happily hoist a read of the decl's sym above the decl
       itself otherwise). Inline rather than calling subtree_directly_
       mutates to avoid recursing back through this helper. */
    if (stmt->ast_type == AST_DECL && stmt->declvar && stmt->sym
        && subtree_mentions(cand, stmt->sym)) {
        return 1;
    }
    sdm_ctx sc = { cand, 0 };
    ast_for_each_child(stmt, sdm_visit, &sc);
    return sc.found;
}

static Node *synthesize_walk(Node *node);

static int subtree_size(Node *n);

static void size_visit(const AstSlot *slot, void *ctx)
{
    int *total = (int *)ctx;
    *total += subtree_size(ast_slot_get(slot));
}

/* Subtree node count — used to pick the largest shared sub-expression
   first. Replacing the largest first removes any smaller candidates
   that were embedded inside it, so we don't waste decls on now-absent
   matches. */
static int subtree_size(Node *n)
{
    if (!n) return 0;
    int total = 1;
    ast_for_each_child(n, size_visit, &total);
    return total;
}

/* Find the most attractive cluster in `bag`: count ≥ 2, passes the
   per-stmt invalidation rules, and (tie-break) largest exemplar.
   Returns the index in `bag` of a representative occurrence, or -1. */
static int pick_synth_target(array *bag, Node *stmt)
{
    int n = (int)array_len(bag);
    int *cluster = calloc(n, sizeof(int));
    int *count = NULL;
    int *size  = NULL;
    int best_idx = -1;
    int best_size = -1;
    for (int k = 0; k < n; k++) cluster[k] = -1;
    int next_id = 0;
    for (int k = 0; k < n; k++) {
        if (cluster[k] >= 0) continue;
        cluster[k] = next_id++;
        for (int m = k + 1; m < n; m++)
            if (cluster[m] < 0
                && nodes_equivalent(array_get_byindex(bag, k),
                                    array_get_byindex(bag, m)))
                cluster[m] = cluster[k];
    }
    count = calloc(next_id, sizeof(int));
    size  = calloc(next_id, sizeof(int));
    int *first_idx = calloc(next_id, sizeof(int));
    for (int k = 0; k < next_id; k++) first_idx[k] = -1;
    for (int k = 0; k < n; k++) {
        count[cluster[k]]++;
        if (first_idx[cluster[k]] < 0) {
            first_idx[cluster[k]] = k;
            size[cluster[k]] = subtree_size(array_get_byindex(bag, k));
        }
    }
    /* A call or an indirect store in the stmt can write a global or an
       address-escaped local without naming either — see the aliasing
       facts above and adr/0082. */
    int opaque_write = stmt_has_call_or_asm(stmt) || aopt_has_indirect_write(stmt);
    for (int cid = 0; cid < next_id; cid++) {
        if (count[cid] < 2) continue;
        Node *cand = array_get_byindex(bag, first_idx[cid]);
        if (stmt_directly_mutates_cand_sym(stmt, cand)) continue;
        if (opaque_write && aopt_reads_aliased_mem(cand)) continue;
        /* #261: only hoist if cycle-cost model says it pays. Reject
           candidates where the recompute_total <= hoist_total
           (compute-once + store + N loads from a synth-temp slot
           that always_interferes pins deep in the frame). */
        if (!cse_hoist_profitable(cand, count[cid])) continue;
        if (size[cid] > best_size) {
            best_size = size[cid];
            best_idx  = first_idx[cid];
        }
    }
    free(first_idx);
    free(size);
    free(count);
    free(cluster);
    return best_idx;
}

/* True if this stmt ends a CSE-synthesis segment. We can't hoist a
   shared subexpression across a control-flow alternative (the IF body
   may not run, hoisting would change evaluation count), or across a
   label / jump / return / opaque block (asm / __critical). Function
   calls *within* a stmt do NOT break the segment — they're handled by
   per-candidate validation (calls invalidate only candidates that read
   a global). */
static int is_synth_segment_breaker(Node *s)
{
    if (!s) return 0;
    switch (s->ast_type) {
    case AST_LABEL:
    case AST_JUMP:
    case AST_RETURN:
    case AST_IF:
    case AST_TERNARY:
    case AST_SWITCH:
    case AST_SWITCH_CASE:
    case AST_ASM:
    case AST_PREBUILT:
    case AST_CRITICAL:
        return 1;
    default:
        return 0;
    }
}

/* Pick the largest shared SEF subexpression from the bag whose
   validation passes against EVERY stmt in the segment. */
static int pick_synth_target_segment(array *bag, array *stmts,
                                     int seg_start, int seg_end_excl)
{
    int n = (int)array_len(bag);
    if (n < 2) return -1;
    int *cluster = calloc(n, sizeof(int));
    for (int k = 0; k < n; k++) cluster[k] = -1;
    int next_id = 0;
    for (int k = 0; k < n; k++) {
        if (cluster[k] >= 0) continue;
        cluster[k] = next_id++;
        for (int m = k + 1; m < n; m++)
            if (cluster[m] < 0
                && nodes_equivalent(array_get_byindex(bag, k),
                                    array_get_byindex(bag, m)))
                cluster[m] = cluster[k];
    }
    int *count = calloc(next_id, sizeof(int));
    int *first_idx = calloc(next_id, sizeof(int));
    int *size = calloc(next_id, sizeof(int));
    for (int k = 0; k < next_id; k++) first_idx[k] = -1;
    for (int k = 0; k < n; k++) {
        count[cluster[k]]++;
        if (first_idx[cluster[k]] < 0) {
            first_idx[cluster[k]] = k;
            size[cluster[k]] = subtree_size(array_get_byindex(bag, k));
        }
    }
    /* Pre-compute segment-wide opaque-write presence: a call/asm, or an
       indirect store. Either can write a global or an address-escaped
       local without naming it (adr/0082). */
    int seg_has_call = 0;
    for (int k = seg_start; k < seg_end_excl; k++) {
        Node *sk = array_get_byindex(stmts, k);
        if (stmt_has_call_or_asm(sk) || aopt_has_indirect_write(sk)) {
            seg_has_call = 1;
            break;
        }
    }
    int best_idx = -1;
    int best_size = -1;
    for (int cid = 0; cid < next_id; cid++) {
        if (count[cid] < 2) continue;
        Node *cand = array_get_byindex(bag, first_idx[cid]);
        /* (1) reject if any var the cand reads is directly written
              somewhere in the segment. */
        int mutated = 0;
        for (int k = seg_start; k < seg_end_excl; k++) {
            if (stmt_directly_mutates_cand_sym(array_get_byindex(stmts, k), cand)) {
                mutated = 1;
                break;
            }
        }
        if (mutated) continue;
        /* (2) an opaque write in the segment may modify a global or an
              address-escaped local — only those; a local whose address is
              never taken cannot be aliased. */
        if (seg_has_call && aopt_reads_aliased_mem(cand)) continue;
        /* #261: cycle-cost gate, same logic as pick_synth_target. */
        if (!cse_hoist_profitable(cand, count[cid])) continue;
        if (size[cid] > best_size) {
            best_size = size[cid];
            best_idx = first_idx[cid];
        }
    }
    free(first_idx); free(size); free(count); free(cluster);
    return best_idx;
}

/* Process one segment: stmts[start..end_excl). Repeatedly pick the
   largest shared SEF subexpression and hoist a `1cse_<n>` decl at
   the segment start; replace occurrences in every stmt of the
   segment. Returns the count of decls inserted. */
static int synthesize_segment(array *stmts, int start, int end_excl)
{
    int hoisted = 0;
    if (end_excl - start < 2) return 0;
    for (int guard = 0; guard < 16; guard++) {
        array *bag = array_init(NULL);
        for (int k = start; k < end_excl; k++) {
            collect_sef_subtrees(array_get_byindex(stmts, k), bag);
        }
        if ((int)array_len(bag) < 2) { array_free(bag); break; }
        int chosen = pick_synth_target_segment(bag, stmts, start, end_excl);
        if (chosen < 0) { array_free(bag); break; }
        Node *cand = array_get_byindex(bag, chosen);
        SYMBOL *sym = cse_make_stub_sym(cand->type);
        Node *decl = calloc(1, sizeof(Node));
        decl->ast_type = AST_DECL;
        decl->sym = sym;
        decl->declvar = clone_subtree(cand);
        decl->type = cand->type;
        decl->filename = cand->filename;
        decl->line = cand->line;
        decl->level = cand->level;
        decl->block = cand->block;
        array_insert(stmts, start, decl);
        start++;
        end_excl++;
        hoisted++;
        for (int k = start; k < end_excl; k++) {
            Node *t = array_get_byindex(stmts, k);
            Node *r = cse_replace_walk(t, cand, sym, cand->type);
            if (r != t) array_set_byindex(stmts, k, r);
        }
        array_free(bag);
    }
    return hoisted;
}

/* Per-stmt synthesis (Q15b) + cross-stmt segment synthesis (Q20).
   Segment-level runs first so cross-stmt duplicates get folded into a
   single temp — per-stmt then cleans up any intra-stmt duplicates that
   remain (e.g. inside a control-flow stmt that broke the segment). */
static void synthesize_in_compound(array *stmts)
{
    if (!stmts) return;

    /* Phase 1: cross-stmt segment synthesis. */
    int i = 0;
    while (i < (int)array_len(stmts)) {
        Node *s = array_get_byindex(stmts, i);
        if (s == NULL || is_synth_segment_breaker(s)) {
            i++;
            continue;
        }
        int j = i;
        while (j < (int)array_len(stmts)) {
            Node *t = array_get_byindex(stmts, j);
            if (t == NULL || is_synth_segment_breaker(t)) break;
            j++;
        }
        if (j - i >= 2) {
            int hoisted = synthesize_segment(stmts, i, j);
            j += hoisted;
        }
        i = j;
    }

    /* Phase 2: per-stmt synthesis. Iterates over the already-segmented
       stmt list. Inside a control-flow stmt (IF / SWITCH / TERNARY) the
       cond / then / els still gets visited via the walker recursion;
       per-stmt synthesis at this level catches multi-occurrence patterns
       within a SINGLE such stmt. */
    for (int i = 0; i < (int)array_len(stmts); i++) {
        Node *s = array_get_byindex(stmts, i);
        if (!s) continue;
        switch (s->ast_type) {
        case AST_LABEL: case AST_JUMP: case AST_ASM:
        case AST_UNDECL: case AST_LITERAL:
            continue;
        default: break;
        }
        for (int guard = 0; guard < 16; guard++) {
            array *bag = array_init(NULL);
            collect_sef_subtrees(array_get_byindex(stmts, i), bag);
            if ((int)array_len(bag) < 2) { array_free(bag); break; }
            int chosen = pick_synth_target(bag, array_get_byindex(stmts, i));
            if (chosen < 0) { array_free(bag); break; }
            Node *cand = array_get_byindex(bag, chosen);
            SYMBOL *sym = cse_make_stub_sym(cand->type);
            Node *decl = calloc(1, sizeof(Node));
            decl->ast_type = AST_DECL;
            decl->sym = sym;
            decl->declvar = clone_subtree(cand);
            decl->type = cand->type;
            decl->filename = cand->filename;
            decl->line = cand->line;
            decl->level = cand->level;
            decl->block = cand->block;
            array_insert(stmts, i, decl);
            i++;     /* s is now at i+1; bump i to point at s again */
            Node *new_s = cse_replace_walk(array_get_byindex(stmts, i),
                                           cand, sym, cand->type);
            array_set_byindex(stmts, i, new_s);
            array_free(bag);
        }
    }
    /* Recurse into nested compounds. */
    for (int i = 0; i < (int)array_len(stmts); i++) {
        Node *s = array_get_byindex(stmts, i);
        Node *r = synthesize_walk(s);
        if (r != s) array_set_byindex(stmts, i, r);
    }
}

static void synth_visit(const AstSlot *slot, void *ctx)
{
    (void)ctx;
    Node *n = ast_slot_get(slot);
    if (!n) return;
    Node *r = synthesize_walk(n);
    if (r != n) ast_slot_set(slot, r);
}

static Node *synthesize_walk(Node *node)
{
    if (!node) return NULL;
    if (node->ast_type == AST_COMPOUND_STMT) {
        synthesize_in_compound(node->stmts);
        return node;
    }
    ast_for_each_child(node, synth_visit, NULL);
    return node;
}

Node *ast_cse_synthesize(Node *root)
{
    if (!root) return NULL;
    return synthesize_walk(root);
}

/* ----- Loop-Invariant Code Motion ------------------------------------ */

/*
 * Hoists SEF "safe-to-hoist" subexpressions out of loop bodies. Loops
 * are detected structurally: an AST_LABEL followed (at the same
 * compound-stmt level) by an AST_JUMP whose target is that label is a
 * back-edge — the body lives between them, the LABEL itself is the
 * preheader insertion point.
 *
 * Safety: we only hoist expressions that would be safe to evaluate
 * even if the loop ran zero times. That excludes division (could
 * trap), modulo, and pointer derefs (could fault on a stale/invalid
 * pointer). Reads of named locals / globals are fine — those are
 * always valid as long as the symbol is in scope.
 *
 * Invariance: a candidate is invariant if no symbol it reads is
 * directly written within the body, and (if the body contains a call
 * or asm) the candidate reads no globals.
 *
 * Synthesis: stub `1licm_<n>` SYMBOL (same shape as Q15b's
 * `1cse_<n>` — no symtab/locptr mutation; print walker only reads
 * sym->name). Decl is inserted at the LABEL's slot, shifting the
 * LABEL down by one.
 *
 * Per loop, we iterate to a fixed point: each pass extracts the
 * largest available invariant and re-collects from the modified body
 * (so smaller invariants subsumed by a larger one don't get separate
 * decls). Capped at 16 rounds.
 */

/* True if `n` is safe to evaluate even when the loop body would not
   have executed. Excludes division, modulo, and pointer derefs that
   could fault. Plain LV/GV reads are fine. */
static int is_safe_to_hoist(Node *n)
{
    if (!n) return 1;
    if (!is_side_effect_free(n)) return 0;
    switch (n->ast_type) {
    case OP_DIV: case OP_MOD:
        return 0;
    case OP_DEREF: case AST_DEREF:
        if (n->operand && (n->operand->ast_type == AST_LOCAL_VAR
                        || n->operand->ast_type == AST_GLOBAL_VAR))
            return 1;
        return 0;
    case AST_LITERAL:
    case AST_STR_LIT:
    case AST_LOCAL_VAR:
    case AST_GLOBAL_VAR:
        return 1;
    case OP_NEG: case OP_COMP: case OP_LNEG:
    case OP_CAST: case OP_SIZEOF:
        return is_safe_to_hoist(n->operand);
    case OP_ADD: case OP_SUB: case OP_MULT:
    case OP_AND: case OP_OR:  case OP_XOR:
    case OP_EQ:  case OP_NE:
    case OP_LT:  case OP_LE: case OP_GT: case OP_GE:
    case OP_SSHR: case OP_SSHL: case OP_USHR: case OP_USHL:
    case OP_OROR: case OP_ANDAND:
        return is_safe_to_hoist(n->left) && is_safe_to_hoist(n->right);
    default:
        return 0;
    }
}

typedef struct licm_mod_ctx {
    sym_set *modified;
    int *has_call;
} licm_mod_ctx;

static void licm_compute_modified(Node *node, sym_set *modified, int *has_call);

static void licm_mod_visit(const AstSlot *slot, void *ctx)
{
    licm_mod_ctx *mc = (licm_mod_ctx *)ctx;
    Node *n = ast_slot_get(slot);
    if (n) licm_compute_modified(n, mc->modified, mc->has_call);
}

/* Walk body collecting (a) every sym written/escaped, (b) whether any
   call or asm appears. */
static void licm_compute_modified(Node *node, sym_set *modified, int *has_call)
{
    if (!node) return;
    switch (node->ast_type) {
    case AST_ASM:
    case AST_PREBUILT:
        *has_call = 1;
        break;
    case AST_FUNC_CALL:
    case AST_FUNCPTR_CALL:
    case AST_CRITICAL:
        *has_call = 1;
        break;
    case AST_DECL:
        /* The new local being declared is mutated (initialized) here. */
        if (node->sym) sym_set_add(modified, node->sym);
        break;
    case OP_ASSIGN:
    case OP_AADD: case OP_ASUB: case OP_AMULT:
    case OP_ADIV: case OP_AMOD:
    case OP_AAND: case OP_AOR:  case OP_AXOR:
    case OP_ASSHR: case OP_ASSHL:
        /* A store through a computed address names no symbol to add to
           `modified`, so it has to be as opaque as a call. */
        if (aopt_write_is_indirect(node->left, node->ast_type == OP_ASSIGN))
            *has_call = 1;
        if (node->left) {
            Node *l = node->left;
            SYMBOL *t = NULL;
            if (l->ast_type == AST_LOCAL_VAR || l->ast_type == AST_GLOBAL_VAR) t = l->sym;
            else if (l->ast_type == OP_DEREF && l->operand
                  && (l->operand->ast_type == AST_LOCAL_VAR
                   || l->operand->ast_type == AST_GLOBAL_VAR)) t = l->operand->sym;
            if (t) sym_set_add(modified, t);
        }
        break;
    case OP_PRE_INC: case OP_POST_INC:
    case OP_PRE_DEC: case OP_POST_DEC:
        if (aopt_write_is_indirect(node->operand, 1))
            *has_call = 1;
        if (node->operand) {
            Node *o = node->operand;
            SYMBOL *t = NULL;
            if (o->ast_type == AST_LOCAL_VAR || o->ast_type == AST_GLOBAL_VAR) t = o->sym;
            else if (o->ast_type == OP_DEREF && o->operand
                  && (o->operand->ast_type == AST_LOCAL_VAR
                   || o->operand->ast_type == AST_GLOBAL_VAR)) t = o->operand->sym;
            if (t) sym_set_add(modified, t);
        }
        break;
    case OP_ADDR: case AST_ADDR:
        if (node->operand && node->operand->ast_type == AST_LOCAL_VAR
            && node->operand->sym) sym_set_add(modified, node->operand->sym);
        break;
    default:
        break;
    }
    licm_mod_ctx mc = { modified, has_call };
    ast_for_each_child(node, licm_mod_visit, &mc);
}

typedef struct srm_ctx {
    sym_set *modified;
    int has_call;
    int found;
} srm_ctx;

static int subtree_reads_modified(Node *expr, sym_set *modified, int has_call);

static void srm_visit(const AstSlot *slot, void *ctx)
{
    srm_ctx *sc = (srm_ctx *)ctx;
    if (sc->found) return;
    Node *n = ast_slot_get(slot);
    if (n && subtree_reads_modified(n, sc->modified, sc->has_call))
        sc->found = 1;
}

/* True if `expr` reads any sym in `modified`, or (if has_call) reads
   any global. Conservative: an unknown variant's children are walked
   (an unrecognised expression that happens to read modified state
   defeats hoisting rather than enabling a wrong hoist). */
static int subtree_reads_modified(Node *expr, sym_set *modified, int has_call)
{
    if (!expr) return 0;
    if (expr->ast_type == AST_LOCAL_VAR)
        return sym_set_contains(modified, expr->sym)
            || (has_call && aopt_sym_aliased(expr->sym));
    if (expr->ast_type == AST_GLOBAL_VAR)
        return has_call || sym_set_contains(modified, expr->sym);
    srm_ctx sc = { modified, has_call, 0 };
    ast_for_each_child(expr, srm_visit, &sc);
    return sc.found;
}

/* Collect candidate invariant subtrees. A candidate is the LARGEST
   invariant subtree at its location: we don't recurse into a subtree
   we've already classified as invariant. */
/* [licm-store-addr] a candidate found in a store target's address has to contain a scaled
   index (a shift or a multiply): a bare `p + constant` is folded into the access by the code
   generator, so hoisting it only adds a setup and a slot. A bare shift of a variable (`i << 2`)
   is about as cheap to recompute as to reload, so it stays too. */
static int licm_store_addr_mode;
static int licm_small_trips;     /* the loop being processed runs at most two trips */

static int has_scaled_index(Node *n)
{
    if (!n) return 0;
    if (n->ast_type == OP_SSHL || n->ast_type == OP_USHL || n->ast_type == OP_MULT) return 1;
    if (n->ast_type == OP_DEREF || n->ast_type == AST_DEREF || n->ast_type == OP_CAST
        || n->ast_type == OP_ADD || n->ast_type == OP_SUB)
        return has_scaled_index(n->operand) || has_scaled_index(n->left) || has_scaled_index(n->right);
    return 0;
}

static void licm_collect_invariants(Node *node, sym_set *modified, int has_call, array *bag)
{
    if (!node) return;
    if (is_cse_interesting(node)
        && is_safe_to_hoist(node)
        && !subtree_reads_modified(node, modified, has_call)
        && (!licm_store_addr_mode
            || (has_scaled_index(node) && node->ast_type != OP_SSHL && node->ast_type != OP_USHL))) {
        /* Under --opt-code-size a small invariant is cheaper recomputed than
           stored to a temporary at the loop entry and reloaded at each use. */
        if (c_opt_code_size && !opt_disabled("licm-min-size")
            && subtree_size(node) < 6) return;
        array_add(bag, node);
        return;
    }
    switch (node->ast_type) {
    case AST_LITERAL: case AST_STR_LIT: case AST_LOCAL_VAR: case AST_GLOBAL_VAR:
    case AST_LABEL: case AST_JUMP: case AST_UNDECL:
    case AST_INIT_STATIC: case AST_ASM:
        return;
    case AST_FUNC_CALL: case AST_FUNCPTR_CALL:
        for (int i = 0; i < (int)array_len(node->args); i++)
            licm_collect_invariants(array_get_byindex(node->args, i), modified, has_call, bag);
        if (node->callee)
            licm_collect_invariants(node->callee, modified, has_call, bag);
        return;
    case AST_COMPOUND_STMT: case AST_INIT_LIST:
        for (int i = 0; i < (int)array_len(node->stmts); i++)
            licm_collect_invariants(array_get_byindex(node->stmts, i), modified, has_call, bag);
        return;
    case AST_RETURN:
        licm_collect_invariants(node->retval, modified, has_call, bag);
        return;
    case AST_IF: case AST_TERNARY:
        licm_collect_invariants(node->cond, modified, has_call, bag);
        licm_collect_invariants(node->then, modified, has_call, bag);
        licm_collect_invariants(node->els,  modified, has_call, bag);
        return;
    case AST_SWITCH:
        licm_collect_invariants(node->sw_expr, modified, has_call, bag);
        licm_collect_invariants(node->sw_body, modified, has_call, bag);
        return;
    case AST_SWITCH_CASE:
        licm_collect_invariants(node->sw_value, modified, has_call, bag);
        return;
    case AST_DECL:
        licm_collect_invariants(node->declvar, modified, has_call, bag);
        return;
    case AST_CRITICAL:
        licm_collect_invariants(node->operand, modified, has_call, bag);
        return;
    case OP_ASSIGN:
    case OP_AADD: case OP_ASUB: case OP_AMULT:
    case OP_ADIV: case OP_AMOD:
    case OP_AAND: case OP_AOR:  case OP_AXOR:
    case OP_ASSHR: case OP_ASSHL:
        /* RHS is rvalue, walk it. The LHS is an lvalue, so it is never hoisted whole
           (it is the store target), but when it is `*addr` the address computation
           is an ordinary value: `s[i][j] ^= x` has the invariant `s + i*4` in it.
           [licm-store-addr] */
        if (node->right) licm_collect_invariants(node->right, modified, has_call, bag);
        if (node->left && !opt_disabled("licm-store-addr")
            && !(licm_small_trips && !opt_disabled("licm-store-addr-trips"))) {
            licm_store_addr_mode = 1;
            if ((node->left->ast_type == OP_DEREF || node->left->ast_type == AST_DEREF)
                && node->left->operand)
                licm_collect_invariants(node->left->operand, modified, has_call, bag);
            else if (node->ast_type == OP_ASSIGN && node->left->ast_type != AST_LOCAL_VAR
                     && node->left->ast_type != AST_GLOBAL_VAR)
                licm_collect_invariants(node->left, modified, has_call, bag);  /* an address */
            licm_store_addr_mode = 0;
        }
        return;
    case OP_PRE_INC: case OP_POST_INC: case OP_PRE_DEC: case OP_POST_DEC:
        return;     /* operand is the lvalue being mutated */
    case OP_NEG: case OP_COMP: case OP_LNEG:
    case OP_DEREF: case AST_DEREF:
    case OP_ADDR:  case AST_ADDR:
    case OP_CAST:  case OP_SIZEOF:
        if (node->operand) licm_collect_invariants(node->operand, modified, has_call, bag);
        return;
    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV: case OP_MOD:
    case OP_AND: case OP_OR:  case OP_XOR:
    case OP_EQ:  case OP_NE:
    case OP_LT:  case OP_LE: case OP_GT: case OP_GE:
    case OP_SSHR: case OP_SSHL: case OP_USHR: case OP_USHL:
    case OP_OROR: case OP_ANDAND:
        licm_collect_invariants(node->left,  modified, has_call, bag);
        licm_collect_invariants(node->right, modified, has_call, bag);
        return;
    default:
        return;
    }
}

/* Pick the largest invariant from the bag. Returns the bag index, or
   -1 if empty. */
static int pick_largest_invariant(array *bag)
{
    int n = (int)array_len(bag);
    int best = -1;
    int best_size = -1;
    for (int i = 0; i < n; i++) {
        Node *cand = array_get_byindex(bag, i);
        int sz = subtree_size(cand);
        if (sz > best_size) { best_size = sz; best = i; }
    }
    return best;
}

typedef struct sctj_ctx {
    int label_id;
    int found;
} sctj_ctx;

static int stmt_contains_jump_to(Node *node, int label_id);

static void sctj_visit(const AstSlot *slot, void *ctx)
{
    sctj_ctx *c = (sctj_ctx *)ctx;
    if (c->found) return;
    Node *n = ast_slot_get(slot);
    if (n && stmt_contains_jump_to(n, c->label_id)) c->found = 1;
}

/* Recursively check whether `node` contains an AST_JUMP that targets
   `label_id`. Used to detect back-edges that are nested inside
   if/ternary/compound (do-while builds the back-edge as an IF whose
   then is `goto top`). */
static int stmt_contains_jump_to(Node *node, int label_id)
{
    if (!node) return 0;
    switch (node->ast_type) {
    case AST_JUMP:
        return node->label == label_id;
    case AST_SWITCH:
        if (node->sw_default_label == label_id) return 1;
        if (node->sw_exit_label == label_id) return 1;
        break;
    case AST_SWITCH_CASE:
        if (node->sw_label == label_id) return 1;
        break;
    default:
        break;
    }
    sctj_ctx c = { label_id, 0 };
    ast_for_each_child(node, sctj_visit, &c);
    return c.found;
}

/* Find the LAST same-compound-level stmt that contains a JUMP to
   `label_id` (directly or nested). The last one is taken so a
   conditional `continue` doesn't prematurely truncate the loop body. */
static int find_loop_close_idx(array *stmts, int label_idx, int label_id)
{
    int n = (int)array_len(stmts);
    int best = -1;
    for (int i = label_idx + 1; i < n; i++) {
        Node *s = array_get_byindex(stmts, i);
        if (s && stmt_contains_jump_to(s, label_id)) best = i;
    }
    return best;
}

/* A literal's value as int64. Integer literals keep their bits. A float
   that does not fit is clamped: converting it is undefined on the host. */
static int64_t tc_i64(const Node *n)
{
    zdouble v;
    if (!n) return 0;
    if (n->int_literal) return (int64_t)n->ival;
    v = n->zval;
    if (v >= (zdouble)INT64_MAX) return INT64_MAX;
    if (v <= (zdouble)INT64_MIN) return INT64_MIN;
    return (int64_t)v;
}

/* [licm-store-addr-trips] A loop that provably runs at most two trips repays no hoisted store
   address: the setup and the frame slot cost as much as the recompute they save. The count is
   read off the usual counted shape (`i = X; label: if (i < B / i <= B) ...; step; goto label`)
   where B - X is a constant. Only a heuristic: a body that also changes `i` just makes the
   estimate wrong, which cannot change what the program computes. Returns the trip count, or -1. */
static Node *tc_base(Node *n, int64_t *k)
{
    *k = 0;
    while (n && n->ast_type == OP_CAST && n->operand) n = n->operand;
    if (n && n->ast_type == AST_LITERAL) { *k = tc_i64(n); return NULL; }
    if (n && n->ast_type == OP_ADD && n->right && n->right->ast_type == AST_LITERAL) {
        *k = tc_i64(n->right);
        return n->left;
    }
    if (n && n->ast_type == OP_SUB && n->right && n->right->ast_type == AST_LITERAL) {
        /* Negate in unsigned. The two's complement of INT64_MIN is itself. */
        *k = (int64_t)(0ull - (uint64_t)tc_i64(n->right));
        return n->left;
    }
    return n;
}

static int tc_has_inc(Node *n, SYMBOL *sym);
static void tc_inc_visit(const AstSlot *slot, void *ctx)
{
    int *found = (int *)ctx;
    if (!*found && tc_has_inc(ast_slot_get(slot), NULL)) *found = 1;
}
static SYMBOL *tc_target;
/* the parser makes a SYMBOL per reference in some paths, so compare by name as well */
static int tc_same_sym(SYMBOL *a, SYMBOL *b)
{
    return a == b || (a && b && !strcmp(a->name, b->name));
}
static int tc_has_inc(Node *n, SYMBOL *sym)
{
    int found = 0;
    if (!n) return 0;
    if (sym) tc_target = sym;
    if ((n->ast_type == OP_PRE_INC || n->ast_type == OP_POST_INC) && n->operand
        && n->operand->ast_type == AST_LOCAL_VAR && tc_same_sym(n->operand->sym, tc_target))
        return 1;
    ast_for_each_child(n, tc_inc_visit, &found);
    return found;
}

static int licm_const_trips(array *stmts, int label_idx, int body_end_excl)
{
    Node *c = array_get_byindex(stmts, label_idx + 1);
    if (!c || (c->ast_type != AST_IF && c->ast_type != AST_TERNARY) || !c->cond) return -1;
    Node *cd = c->cond;
    if ((cd->ast_type != OP_LT && cd->ast_type != OP_LE) || !cd->left || !cd->right) return -1;
    Node *iv = cd->left;
    while (iv && (iv->ast_type == OP_CAST) && iv->operand) iv = iv->operand;
    if (!iv || (iv->ast_type != OP_DEREF && iv->ast_type != AST_DEREF) || !iv->operand
        || iv->operand->ast_type != AST_LOCAL_VAR)
        return -1;
    SYMBOL *isym = iv->operand->sym;
    /* a ++ of i somewhere in the body */
    int stepped = 0;
    for (int k = label_idx + 2; k < body_end_excl && !stepped; k++)
        stepped = tc_has_inc(array_get_byindex(stmts, k), isym);
    if (!stepped) return -1;
    /* the initialisation: the closest earlier assignment to i */
    Node *init = NULL;
    for (int k = label_idx - 1; k >= 0 && k >= label_idx - 4 && !init; k--) {
        Node *s = array_get_byindex(stmts, k);
        if (s && s->ast_type == AST_COMPOUND_STMT && s->stmts) {      /* the `for` init block */
            for (int m = (int)array_len(s->stmts) - 1; m >= 0 && !init; m--) {
                Node *q = array_get_byindex(s->stmts, m);
                if (q && q->ast_type == OP_ASSIGN && q->left && q->left->ast_type == AST_LOCAL_VAR
                    && tc_same_sym(q->left->sym, isym)) init = q->right;
            }
        } else if (s && s->ast_type == OP_ASSIGN && s->left && s->left->ast_type == AST_LOCAL_VAR
                   && tc_same_sym(s->left->sym, isym))
            init = s->right;
    }
    if (!init) return -1;
    int64_t kx, kb;
    Node *bx = tc_base(init, &kx), *bb = tc_base(cd->right, &kb);
    if (bx && bb) { if (!nodes_equivalent(bx, bb)) return -1; }
    else if (bx || bb) return -1;
    /* Same bits as a signed difference when that difference fits.
       An overflowing subtraction is not a counted trip total. */
    {
        uint64_t ud = (uint64_t)kb - (uint64_t)kx;
        int64_t t;
        if (cd->ast_type == OP_LE)
            ud += 1;
        t = (int64_t)ud;
        return t < 0 ? 0 : (int)t;
    }
}

static int licm_temp_seq = 0;

static SYMBOL *make_licm_stub_sym(Type *type)
{
    SYMBOL *s = calloc(1, sizeof(SYMBOL));
    /* Leading digit — guaranteed non-colliding with C identifiers
       (see cse_make_stub_sym for rationale). */
    snprintf(s->name, sizeof(s->name), "1licm_%d", licm_temp_seq++);
    /* Decay arrays to pointers — the hoisted expression's "value" is
       the array's first-element address, which fits in a 2-byte
       pointer slot. Storing it as KIND_ARRAY would ask the walker
       to allocate a full array temp, which it can't. After decay
       the temp behaves like any other pointer-typed local. */
    if (type && type->kind == KIND_ARRAY && type->ptr) {
        type = make_pointer(type->ptr);
    }
    s->ident = ID_VARIABLE;
    s->type = type ? type->kind : KIND_INT;
    s->ctype = type;
    s->storage = STKLOC;
    return s;
}

/* Per-loop processing. body_end_excl is one-past-last body stmt:
   for/while loops pass jump_idx (excluding the top-level JUMP), do-while
   loops pass close_idx + 1 (including the IF that wraps the back-jump).
   Returns the count of decls inserted. */
static int licm_process_loop(array *stmts, int label_idx, int body_end_excl)
{
    int hoisted = 0;
    int trips = licm_const_trips(stmts, label_idx, body_end_excl);
    licm_small_trips = trips >= 0 && trips <= 2;
    for (int guard = 0; guard < 16; guard++) {
        sym_set modified;
        sym_set_init(&modified);
        int has_call = 0;
        for (int k = label_idx + 1; k < body_end_excl; k++) {
            Node *s = array_get_byindex(stmts, k);
            licm_compute_modified(s, &modified, &has_call);
        }
        array *bag = array_init(NULL);
        for (int k = label_idx + 1; k < body_end_excl; k++) {
            Node *s = array_get_byindex(stmts, k);
            licm_collect_invariants(s, &modified, has_call, bag);
        }
        int chosen = pick_largest_invariant(bag);
        if (chosen < 0) {
            sym_set_free(&modified);
            array_free(bag);
            break;
        }
        Node *cand = array_get_byindex(bag, chosen);
        SYMBOL *sym = make_licm_stub_sym(cand->type);
        Node *decl = calloc(1, sizeof(Node));
        decl->ast_type = AST_DECL;
        decl->sym = sym;
        decl->declvar = clone_subtree(cand);
        decl->type = cand->type;
        decl->filename = cand->filename;
        decl->line = cand->line;
        decl->level = cand->level;
        decl->block = cand->block;
        array_insert(stmts, label_idx, decl);
        label_idx++;
        body_end_excl++;
        hoisted++;
        for (int k = label_idx + 1; k < body_end_excl; k++) {
            Node *t = array_get_byindex(stmts, k);
            Node *r = cse_replace_walk(t, cand, sym, cand->type);
            if (r != t) array_set_byindex(stmts, k, r);
        }
        sym_set_free(&modified);
        array_free(bag);
    }
    licm_small_trips = 0;
    return hoisted;
}

static Node *licm_walk(Node *node);

static void licm_walk_compound(array *stmts)
{
    /* Recurse first (deepest-first: process inner loops before outer). */
    for (int i = 0; i < (int)array_len(stmts); i++) {
        Node *s = array_get_byindex(stmts, i);
        Node *r = licm_walk(s);
        if (r != s) array_set_byindex(stmts, i, r);
    }
    /* Then loops at this level. */
    int i = 0;
    while (i < (int)array_len(stmts)) {
        Node *s = array_get_byindex(stmts, i);
        if (s && s->ast_type == AST_LABEL) {
            int close_idx = find_loop_close_idx(stmts, i, s->label);
            if (close_idx > i) {
                /* Body span is exclusive of a top-level JUMP (just a
                   goto, no expressions to analyze) but INCLUSIVE of a
                   stmt that merely contains a nested back-jump (e.g.
                   the IF wrapping `goto top` at the bottom of a
                   do-while — the IF's cond is part of each iteration). */
                Node *cs = array_get_byindex(stmts, close_idx);
                int body_end_excl =
                    (cs && cs->ast_type == AST_JUMP) ? close_idx
                                                     : (close_idx + 1);
                int hoisted = licm_process_loop(stmts, i, body_end_excl);
                /* After insertion, advance past the close stmt. */
                i = close_idx + hoisted + 1;
                continue;
            }
        }
        i++;
    }
}

static void licm_visit(const AstSlot *slot, void *ctx)
{
    (void)ctx;
    Node *n = ast_slot_get(slot);
    if (!n) return;
    Node *r = licm_walk(n);
    if (r != n) ast_slot_set(slot, r);
}

static Node *licm_walk(Node *node)
{
    if (!node) return NULL;
    if (node->ast_type == AST_COMPOUND_STMT) {
        licm_walk_compound(node->stmts);
        return node;
    }
    ast_for_each_child(node, licm_visit, NULL);
    return node;
}

Node *ast_licm(Node *root)
{
    if (!root) return NULL;
    return licm_walk(root);
}

/* ----- Dead Store Elimination --------------------------------------- */

/*
 * Backward live-variable analysis at the compound-stmt level. A store
 * to a non-volatile local whose value isn't subsequently read (either
 * because no later stmt mentions it, or because every subsequent
 * mention is also a store before any read) is dead and can be dropped
 * provided the RHS is side-effect-free.
 *
 * The pass operates per AST_COMPOUND_STMT, walking backward, with a
 * `live` set of locals whose current value is live (will be read
 * before being overwritten). Patterns recognised:
 *   - `OP_ASSIGN(LV x, RHS)` with x non-volatile, non-escaped, RHS
 *     SEF, and x not in `live` → drop the assignment.
 *   - `AST_DECL(x = init)` with the same conditions → drop the decl
 *     entirely (the local was never used).
 *
 * Conservative handling for control flow:
 *   - `AST_LABEL`: clears `live` to a "function-wide ever-read" set
 *     (we can't tell what state a back-jump might bring).
 *   - `AST_JUMP` / `AST_RETURN`: liveness AT this point starts from
 *     the return value's USEs only.
 *   - `AST_IF` / `AST_TERNARY`: walk els and then with copies of
 *     `live`, union the resulting live-ins, then process the cond.
 *   - `AST_SWITCH` / `AST_ASM` / `AST_CRITICAL`: opaque — reset to
 *     ever-read.
 *   - Function calls: don't kill locals (no aliasing assumed). Args
 *     are walked for USE info.
 *   - `&local` is detected in a pre-pass and the local marked as
 *     "escaped" (never DSE'd, always considered live).
 */

typedef struct dse_state {
    sym_set escaped;     /* locals whose & has been taken */
    sym_set ever_read;   /* locals referenced anywhere as an rvalue */
    sym_set referenced;  /* locals mentioned anywhere by AST_LOCAL_VAR
                            outside of their own AST_DECL — covers reads,
                            writes, escapes. A sym not in this set has
                            no other use in the function and its decl
                            can be dropped. */
} dse_state;

static void dse_collect_escaped(Node *n, sym_set *escaped);

static void dse_escaped_visit(const AstSlot *slot, void *ctx)
{
    Node *n = ast_slot_get(slot);
    if (n) dse_collect_escaped(n, (sym_set *)ctx);
}

/* Pre-pass: collect every local whose & has been taken. Such locals
   may be modified through the escaped pointer and are conservatively
   treated as always live. */
static void dse_collect_escaped(Node *n, sym_set *escaped)
{
    if (!n) return;
    if ((n->ast_type == OP_ADDR || n->ast_type == AST_ADDR)
        && n->operand && n->operand->ast_type == AST_LOCAL_VAR
        && n->operand->sym) {
        sym_set_add(escaped, n->operand->sym);
    }
    ast_for_each_child(n, dse_escaped_visit, escaped);
}

/* Pre-pass: collect every local that has at least one rvalue read
   anywhere in the function. Used for the conservative LABEL reset.
   Reads are detected at OP_DEREF(AST_LOCAL_VAR), and at LHS of
   compound-assigns / pre-post-step (which read-then-write). */
typedef struct { Node **items; int n, cap; } node_seen;

/* Subtrees can be shared by reference (a compound step reuses its index
   expression), so a plain walk is exponential in the nesting; reading a node
   twice adds nothing, so each is visited once. */
static int node_seen_add(node_seen *v, Node *n)
{
    for (int i = 0; i < v->n; i++) if (v->items[i] == n) return 0;
    if (v->n == v->cap) {
        v->cap = v->cap ? v->cap * 2 : 64;
        v->items = realloc(v->items, sizeof(Node *) * v->cap);
    }
    v->items[v->n++] = n;
    return 1;
}

static void dse_collect_ever_read_v(Node *n, sym_set *ever_read, node_seen *seen)
{
    if (!n) return;
    if (!node_seen_add(seen, n)) return;
    switch (n->ast_type) {
    case AST_LITERAL: case AST_STR_LIT: case AST_GLOBAL_VAR:
    case AST_LABEL: case AST_JUMP: case AST_UNDECL:
    case AST_INIT_STATIC: case AST_ASM:
        return;
    case AST_LOCAL_VAR:
        /* Bare LV — caller is responsible for context (LHS of
           OP_ASSIGN doesn't count). For everything else we get here
           from, treat as a read. */
        if (n->sym) sym_set_add(ever_read, n->sym);
        return;
    case OP_DEREF: case AST_DEREF:
        if (n->operand && n->operand->ast_type == AST_LOCAL_VAR && n->operand->sym) {
            sym_set_add(ever_read, n->operand->sym);
        } else {
            dse_collect_ever_read_v(n->operand, ever_read, seen);
        }
        return;
    case OP_ADDR: case AST_ADDR:
        /* &bare-local is not a value read (the escape pass keeps the
           local alive). A folded address expression (&p->member,
           &arr[i]) DOES read the locals inside it — walk the
           subtree. */
        if (n->operand && n->operand->ast_type != AST_LOCAL_VAR
                       && n->operand->ast_type != AST_GLOBAL_VAR)
            dse_collect_ever_read_v(n->operand, ever_read, seen);
        return;
    case AST_FUNC_CALL: case AST_FUNCPTR_CALL:
        for (int i = 0; i < (int)array_len(n->args); i++)
            dse_collect_ever_read_v(array_get_byindex(n->args, i), ever_read, seen);
        if (n->callee) dse_collect_ever_read_v(n->callee, ever_read, seen);
        return;
    case AST_COMPOUND_STMT: case AST_INIT_LIST:
        for (int i = 0; i < (int)array_len(n->stmts); i++)
            dse_collect_ever_read_v(array_get_byindex(n->stmts, i), ever_read, seen);
        return;
    case AST_RETURN:
        dse_collect_ever_read_v(n->retval, ever_read, seen);
        return;
    case AST_IF: case AST_TERNARY:
        dse_collect_ever_read_v(n->cond, ever_read, seen);
        dse_collect_ever_read_v(n->then, ever_read, seen);
        dse_collect_ever_read_v(n->els,  ever_read, seen);
        return;
    case AST_SWITCH:
        dse_collect_ever_read_v(n->sw_expr, ever_read, seen);
        dse_collect_ever_read_v(n->sw_body, ever_read, seen);
        return;
    case AST_SWITCH_CASE:
        dse_collect_ever_read_v(n->sw_value, ever_read, seen);
        return;
    case AST_DECL:
        dse_collect_ever_read_v(n->declvar, ever_read, seen);
        return;
    case AST_CRITICAL:
        dse_collect_ever_read_v(n->operand, ever_read, seen);
        return;
    case OP_ASSIGN:
        /* RHS reads count; LHS does not (it's a write target). */
        dse_collect_ever_read_v(n->right, ever_read, seen);
        /* But if LHS is a complex lvalue (e.g. *(p+i)), the components
           are read — walk via the deref structure. Bare AST_LOCAL_VAR
           on LHS is a write target and should NOT be counted. */
        if (n->left && n->left->ast_type != AST_LOCAL_VAR
                    && n->left->ast_type != AST_GLOBAL_VAR)
            dse_collect_ever_read_v(n->left, ever_read, seen);
        return;
    case OP_AADD: case OP_ASUB: case OP_AMULT:
    case OP_ADIV: case OP_AMOD:
    case OP_AAND: case OP_AOR:  case OP_AXOR:
    case OP_ASSHR: case OP_ASSHL:
        /* Compound assign: LHS is read AND written. */
        dse_collect_ever_read_v(n->left, ever_read, seen);
        dse_collect_ever_read_v(n->right, ever_read, seen);
        return;
    case OP_PRE_INC: case OP_POST_INC: case OP_PRE_DEC: case OP_POST_DEC:
        /* Pre/post step: operand is read AND written. */
        dse_collect_ever_read_v(n->operand, ever_read, seen);
        return;
    default:
        if (n->left)    dse_collect_ever_read_v(n->left, ever_read, seen);
        if (n->right)   dse_collect_ever_read_v(n->right, ever_read, seen);
        if (n->operand) dse_collect_ever_read_v(n->operand, ever_read, seen);
        return;
    }
}

static void dse_collect_ever_read(Node *n, sym_set *ever_read)
{
    node_seen seen = {0};
    dse_collect_ever_read_v(n, ever_read, &seen);
    free(seen.items);
}

static void dse_collect_referenced(Node *n, sym_set *referenced);

static void dse_referenced_visit(const AstSlot *slot, void *ctx)
{
    Node *n = ast_slot_get(slot);
    if (n) dse_collect_referenced(n, (sym_set *)ctx);
}

/* Pre-pass: collect every local mentioned by an AST_LOCAL_VAR
   anywhere in the function — except inside its own AST_DECL's init.
   A sym absent from this set has no references outside its decl, so
   the decl can be dropped entirely (saves stack space). */
static void dse_collect_referenced(Node *n, sym_set *referenced)
{
    if (!n) return;
    if (n->ast_type == AST_LOCAL_VAR) {
        if (n->sym) sym_set_add(referenced, n->sym);
        return;
    }
    ast_for_each_child(n, dse_referenced_visit, referenced);
}

/* Add all locals read by `n` to `live`. Mirrors dse_collect_ever_read
   but writes into the per-walk live set instead of a global. */
static void dse_add_uses(Node *n, sym_set *live)
{
    /* Same shape as dse_collect_ever_read — reuse via a wrapper. */
    dse_collect_ever_read(n, live);
}

/* Walk a compound's stmts backward. May NULL out array entries to
   drop dead stores / dead decls. */
static void dse_walk(Node *node, sym_set *live, dse_state *st);

static void dse_compound(array *stmts, sym_set *live, dse_state *st)
{
    int n = (int)array_len(stmts);
    for (int i = n - 1; i >= 0; i--) {
        Node *s = array_get_byindex(stmts, i);
        if (!s) continue;
        switch (s->ast_type) {
        case AST_LABEL:
            /* Label: any back-jump could come from anywhere, so any
               ever-read local could be live. Reset live = ever_read
               ∪ escaped. */
            sym_set_free(live);
            sym_set_init(live);
            for (int k = 0; k < st->ever_read.n; k++) sym_set_add(live, st->ever_read.items[k]);
            for (int k = 0; k < st->escaped.n; k++)   sym_set_add(live, st->escaped.items[k]);
            break;
        case AST_JUMP:
            /* Jump: liveness at this point is whatever is live at the
               target. Approximate: ever-read ∪ escaped (conservative). */
            sym_set_free(live);
            sym_set_init(live);
            for (int k = 0; k < st->ever_read.n; k++) sym_set_add(live, st->ever_read.items[k]);
            for (int k = 0; k < st->escaped.n; k++)   sym_set_add(live, st->escaped.items[k]);
            break;
        case AST_RETURN:
            /* Return: discard live-after (locals don't survive
               function exit), restart from USE(retval). */
            sym_set_free(live);
            sym_set_init(live);
            for (int k = 0; k < st->escaped.n; k++) sym_set_add(live, st->escaped.items[k]);
            if (s->retval) dse_add_uses(s->retval, live);
            break;
        case AST_DECL: {
            SYMBOL *sym = s->sym;
            /* Truly unused: no other AST_LOCAL_VAR mentions this sym
               anywhere in the function. Drop the entire decl — no
               stack space needed. */
            int truly_unused = (sym && sym->storage == STKLOC
                                && (!sym->ctype || !sym->ctype->isvolatile)
                                && !sym_set_contains(&st->escaped, sym)
                                && !sym_set_contains(&st->referenced, sym)
                                && (s->declvar == NULL
                                    || is_side_effect_free(s->declvar)));
            if (truly_unused) {
                array_set_byindex(stmts, i, NULL);
                break;
            }
            /* Otherwise: var is referenced somewhere (a later assign,
               a read elsewhere). Keep the decl shell — codegen-from-AST
               relies on it for stack allocation — but drop the init if
               its value is overwritten before being read. */
            int drop_init = (sym && sym->storage == STKLOC
                             && (!sym->ctype || !sym->ctype->isvolatile)
                             && !sym_set_contains(&st->escaped, sym)
                             && !sym_set_contains(live, sym)
                             && s->declvar
                             && is_side_effect_free(s->declvar));
            if (drop_init) s->declvar = NULL;
            if (sym) sym_set_remove(live, sym);
            if (s->declvar) dse_add_uses(s->declvar, live);
            break;
        }
        case OP_ASSIGN: {
            /* Simple `x = RHS` where x is a bare local. */
            if (s->left && s->left->ast_type == AST_LOCAL_VAR
                && s->left->sym && s->left->sym->storage == STKLOC) {
                SYMBOL *sym = s->left->sym;
                /* Aggregate sym (struct / array): a bare-LV
                   assignment is actually a *partial* write —
                   sccz80 simplifies `f.a = N` for a bitfield
                   member down to `(= (lv=f) N)` when the field's
                   byte offset is 0, and similar for `arr[0] = N`.
                   Treating it as whole-symbol kill drops earlier
                   writes that targeted *different* bits / bytes
                   (e.g. `f.a = 1; f.b = 2; f.c = 3` would
                   collapse to just `f.c = 3`). Walk uses
                   normally and don't drop. */
                int is_aggregate = (sym->ctype
                    && (sym->ctype->kind == KIND_STRUCT
                     || sym->ctype->kind == KIND_ARRAY));
                if (is_aggregate) {
                    if (s->right) dse_add_uses(s->right, live);
                    break;
                }
                int dropable = ((!sym->ctype || !sym->ctype->isvolatile)
                                && !sym_set_contains(&st->escaped, sym)
                                && !sym_set_contains(live, sym)
                                && s->right && is_side_effect_free(s->right));
                if (dropable) {
                    array_set_byindex(stmts, i, NULL);
                    break;
                }
                sym_set_remove(live, sym);
                if (s->right) dse_add_uses(s->right, live);
                break;
            }
            /* Other LHS forms: walk normally — RHS reads, then LHS
               reads (compound lvalue may have sub-expressions). */
            if (s->right) dse_add_uses(s->right, live);
            if (s->left)  dse_add_uses(s->left, live);
            break;
        }
        case AST_IF:
        case AST_TERNARY: {
            sym_set then_live, els_live;
            sym_set_init(&then_live);
            sym_set_init(&els_live);
            for (int k = 0; k < live->n; k++) {
                sym_set_add(&then_live, live->items[k]);
                sym_set_add(&els_live,  live->items[k]);
            }
            dse_walk(s->then, &then_live, st);
            dse_walk(s->els,  &els_live,  st);
            /* live before IF = then_live ∪ els_live, then add cond reads. */
            sym_set_free(live);
            sym_set_init(live);
            for (int k = 0; k < then_live.n; k++) sym_set_add(live, then_live.items[k]);
            for (int k = 0; k < els_live.n; k++)  sym_set_add(live, els_live.items[k]);
            sym_set_free(&then_live);
            sym_set_free(&els_live);
            if (s->cond) dse_add_uses(s->cond, live);
            break;
        }
        case AST_SWITCH:
            /* Treat conservatively: switch body's branches join in
               complex ways; reset live to ever_read. */
            if (s->sw_body) dse_walk(s->sw_body, live, st);
            sym_set_free(live);
            sym_set_init(live);
            for (int k = 0; k < st->ever_read.n; k++) sym_set_add(live, st->ever_read.items[k]);
            for (int k = 0; k < st->escaped.n; k++)   sym_set_add(live, st->escaped.items[k]);
            if (s->sw_expr) dse_add_uses(s->sw_expr, live);
            break;
        case AST_SWITCH_CASE:
            if (s->sw_value) dse_add_uses(s->sw_value, live);
            break;
        case AST_ASM:
        case AST_CRITICAL:
            /* Opaque — reset to ever_read. */
            sym_set_free(live);
            sym_set_init(live);
            for (int k = 0; k < st->ever_read.n; k++) sym_set_add(live, st->ever_read.items[k]);
            for (int k = 0; k < st->escaped.n; k++)   sym_set_add(live, st->escaped.items[k]);
            if (s->ast_type == AST_CRITICAL && s->operand)
                dse_walk(s->operand, live, st);
            break;
        case AST_COMPOUND_STMT:
            dse_compound(s->stmts, live, st);
            break;
        case AST_FUNC_CALL:
        case AST_FUNCPTR_CALL: {
            for (int k = 0; k < (int)array_len(s->args); k++)
                dse_add_uses(array_get_byindex(s->args, k), live);
            if (s->callee) dse_add_uses(s->callee, live);
            break;
        }
        case AST_LITERAL: case AST_STR_LIT: case AST_LOCAL_VAR: case AST_GLOBAL_VAR:
        case AST_UNDECL: case AST_INIT_STATIC:
            break;
        default:
            /* Compound assign / pre-post-step / arithmetic / etc. —
               compute USEs into live. The "kill" semantics for compound
               assign LHS are subsumed: x is used (read) and the write
               can't be dropped without proving the read result is
               also dead, which is too aggressive without explicit
               handling. So compound assigns only contribute USE. */
            dse_add_uses(s, live);
            break;
        }
    }
}

static void dse_walk(Node *node, sym_set *live, dse_state *st)
{
    if (!node) return;
    switch (node->ast_type) {
    case AST_COMPOUND_STMT:
        dse_compound(node->stmts, live, st);
        return;
    case AST_IF:
    case AST_TERNARY: {
        sym_set then_live, els_live;
        sym_set_init(&then_live);
        sym_set_init(&els_live);
        for (int k = 0; k < live->n; k++) {
            sym_set_add(&then_live, live->items[k]);
            sym_set_add(&els_live,  live->items[k]);
        }
        dse_walk(node->then, &then_live, st);
        dse_walk(node->els,  &els_live,  st);
        sym_set_free(live);
        sym_set_init(live);
        for (int k = 0; k < then_live.n; k++) sym_set_add(live, then_live.items[k]);
        for (int k = 0; k < els_live.n; k++)  sym_set_add(live, els_live.items[k]);
        sym_set_free(&then_live);
        sym_set_free(&els_live);
        if (node->cond) dse_add_uses(node->cond, live);
        return;
    }
    case AST_SWITCH:
        if (node->sw_body) dse_walk(node->sw_body, live, st);
        sym_set_free(live);
        sym_set_init(live);
        for (int k = 0; k < st->ever_read.n; k++) sym_set_add(live, st->ever_read.items[k]);
        for (int k = 0; k < st->escaped.n; k++)   sym_set_add(live, st->escaped.items[k]);
        if (node->sw_expr) dse_add_uses(node->sw_expr, live);
        return;
    case AST_JUMP:
        /* A jump that is the body of an if. The target may read any
           ever-read local, same as a jump in a compound. */
        sym_set_free(live);
        sym_set_init(live);
        for (int k = 0; k < st->ever_read.n; k++) sym_set_add(live, st->ever_read.items[k]);
        for (int k = 0; k < st->escaped.n; k++)   sym_set_add(live, st->escaped.items[k]);
        return;
    case AST_DECL: {
        SYMBOL *sym = node->sym;
        if (sym) sym_set_remove(live, sym);
        if (node->declvar) dse_add_uses(node->declvar, live);
        return;
    }
    case AST_CRITICAL:
        sym_set_free(live);
        sym_set_init(live);
        for (int k = 0; k < st->ever_read.n; k++) sym_set_add(live, st->ever_read.items[k]);
        for (int k = 0; k < st->escaped.n; k++)   sym_set_add(live, st->escaped.items[k]);
        if (node->operand) dse_walk(node->operand, live, st);
        return;
    case OP_ASSIGN:
        if (node->right) dse_add_uses(node->right, live);
        if (node->left && node->left->ast_type == AST_LOCAL_VAR && node->left->sym)
            sym_set_remove(live, node->left->sym);
        else if (node->left)
            dse_add_uses(node->left, live);
        return;
    default:
        dse_add_uses(node, live);
        return;
    }
}

Node *ast_dse(Node *root)
{
    if (!root) return NULL;
    /* Iterate: dropping a store removes the AST_LOCAL_VAR mentions
       from `referenced`, which can in turn make the decl droppable on
       a subsequent pass. Capped to a few rounds; converges quickly in
       practice. */
    for (int iter = 0; iter < 4; iter++) {
        dse_state st;
        sym_set_init(&st.escaped);
        sym_set_init(&st.ever_read);
        sym_set_init(&st.referenced);
        dse_collect_escaped(root, &st.escaped);
        dse_collect_ever_read(root, &st.ever_read);
        dse_collect_referenced(root, &st.referenced);
        sym_set live;
        sym_set_init(&live);
        for (int k = 0; k < st.escaped.n; k++) sym_set_add(&live, st.escaped.items[k]);
        dse_walk(root, &live, &st);
        sym_set_free(&live);
        sym_set_free(&st.escaped);
        sym_set_free(&st.ever_read);
        sym_set_free(&st.referenced);
    }
    return root;
}

/* ----- Driver -------------------------------------------------------- */

/* Rewrite `(post++ X)` → `(pre++ X)` (and `post--` → `pre--`) when
   the expression's value is unused. This is the typical
   `for(...; i++)` and standalone `i++;` shape — the post-step
   walker would otherwise emit an extra "un-step" instruction
   purely to recover the OLD value, which is then discarded.

   Statement context propagates from a function body's outermost
   compound through child statements, and through the then/els
   branches of an AST_TERNARY when the ternary itself is in
   statement context (sccz80 reuses AST_TERNARY for `if`).
   The cond of any IF/TERNARY is value context — no rewrite there.
   AST_DECL.declvar is value context. */
static void demote_post_walk(Node *node, int stmt_ctx);

static void demote_post_at(Node *target)
{
    if (!target) return;
    /* Peel a single OP_DEREF — rvalue() in primary.c wraps a deref
       around step expressions out of habit. */
    if (target->ast_type == OP_DEREF && target->operand)
        target = target->operand;
    if (target->ast_type == OP_POST_INC) target->ast_type = OP_PRE_INC;
    else if (target->ast_type == OP_POST_DEC) target->ast_type = OP_PRE_DEC;
}

static void demote_post_walk(Node *node, int stmt_ctx)
{
    if (!node) return;
    switch (node->ast_type) {
    case AST_COMPOUND_STMT:
        for (int i = 0; i < (int)array_len(node->stmts); i++) {
            Node *s = array_get_byindex(node->stmts, i);
            if (!s) continue;
            demote_post_at(s);
            demote_post_walk(s, 1);
        }
        return;
    case AST_TERNARY:
        /* cond is value context. then / els inherit the parent's
           context — sccz80's AST_TERNARY is reused for both `if`
           statements (statement context, value unused) and true
           ternary expressions (value used). */
        demote_post_walk(node->cond, 0);
        if (stmt_ctx) {
            demote_post_at(node->then);
            demote_post_at(node->els);
        }
        demote_post_walk(node->then, stmt_ctx);
        demote_post_walk(node->els,  stmt_ctx);
        return;
    case AST_IF:
        demote_post_walk(node->cond, 0);
        demote_post_at(node->then);
        demote_post_at(node->els);
        demote_post_walk(node->then, 1);
        demote_post_walk(node->els,  1);
        return;
    case AST_SWITCH:
        demote_post_walk(node->sw_expr, 0);
        demote_post_walk(node->sw_body, 1);
        return;
    case AST_RETURN:
        demote_post_walk(node->retval, 0);
        return;
    case AST_DECL:
        demote_post_walk(node->declvar, 0);
        return;
    case AST_CRITICAL:
        demote_post_walk(node->operand, 1);
        return;
    case AST_FUNC_CALL:
    case AST_FUNCPTR_CALL:
        for (int i = 0; i < (int)array_len(node->args); i++)
            demote_post_walk(array_get_byindex(node->args, i), 0);
        if (node->callee) demote_post_walk(node->callee, 0);
        return;
    /* Terminals — Node uses a UNION for variant fields so reading
       node->left etc. for an AST_LITERAL would return garbage from
       the zdouble bits. Don't recurse for these. */
    case AST_LITERAL:
    case AST_STR_LIT:
    case AST_LOCAL_VAR:
    case AST_GLOBAL_VAR:
    case AST_UNDECL:
    case AST_LABEL:
    case AST_JUMP:
    case AST_INIT_STATIC:
    case AST_ASM:
    case AST_PREBUILT:
    case AST_INIT_LIST:
        return;
    case AST_SWITCH_CASE:
        demote_post_walk(node->sw_value, 0);
        return;
    /* Binops — left/right are real Node*. */
    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV: case OP_MOD:
    case OP_AND: case OP_OR:  case OP_XOR:
    case OP_EQ:  case OP_NE:
    case OP_LT:  case OP_LE:  case OP_GT:  case OP_GE:
    case OP_OROR: case OP_ANDAND:
    case OP_USHR: case OP_USHL: case OP_SSHR: case OP_SSHL:
    case OP_ASSIGN:
    case OP_AADD: case OP_ASUB:
    case OP_AMULT: case OP_ADIV: case OP_AMOD:
    case OP_AAND: case OP_AOR:  case OP_AXOR:
    case OP_ASSHR: case OP_ASSHL:
        demote_post_walk(node->left,  0);
        demote_post_walk(node->right, 0);
        return;
    /* Unops — operand is a real Node*. The step ops themselves
       use this slot too (their operand is the lvalue), and we
       recurse so a step nested in something else still gets
       walked (no-op if value used). */
    case OP_NEG: case OP_COMP: case OP_LNEG:
    case OP_DEREF: case OP_ADDR:
    case AST_DEREF: case AST_ADDR:
    case OP_PRE_INC: case OP_POST_INC:
    case OP_PRE_DEC: case OP_POST_DEC:
    case OP_CAST:
    case OP_SIZEOF:
        demote_post_walk(node->operand, 0);
        return;
    default:
        /* Be conservative for unknown nodes — the union layout
           means a wrong field-access could be a use-after-garbage.
           If a new node type appears, add it explicitly. */
        return;
    }
}

Node *ast_demote_unused_poststep(Node *root)
{
    if (root) demote_post_walk(root, 1);
    return root;
}

/* ----- Loop reversal (count-up → count-down with djnz / dec bc) ------ */

/*
 * Detects the canonical for-loop shape emitted by stmt.c::dofor and
 * rewrites it as AST_LOOP_COUNTDOWN. The Z80 back-edge then becomes
 * `djnz` (8-bit count in B) or `dec bc; ld a,b; or c; jp nz` (16-bit
 * count in BC) — much tighter than `inc + cmp + cond-jp`.
 *
 * v1 preconditions (everything stricter than this declines silently):
 *
 *   for (iv = INIT_LIT; iv < BOUND_LIT; iv++) BODY
 *
 *   - INIT_LIT and BOUND_LIT are AST_LITERALs.
 *   - BOUND_LIT > INIT_LIT (positive trip count).
 *   - cond op is OP_LT, step is `iv++` (post or pre).
 *   - iv is a STKLOC local and IS NOT mentioned anywhere in BODY.
 *   - BODY contains no `break` (jump to the loop's exit label).
 *
 * The parser's for-loop shape at the parent compound is:
 *
 *   stmts[init_idx]      = OP_ASSIGN(LV iv, init_lit)  -- or AST_DECL
 *   stmts[label_idx]     = AST_LABEL l_condition          (entry point)
 *   stmts[label_idx + 1] = AST_TERNARY(cond, NULL, AST_JUMP(exit))
 *   stmts[label_idx + 2] = body (a single Node, may be compound)
 *   stmts[cont_idx]      = AST_LABEL wq.loop               (continue tgt)
 *   stmts[step_idx]      = step (`iv++`)
 *   stmts[back_idx]      = AST_JUMP l_condition            (back-edge)
 *   stmts[back_idx + 1]  = AST_LABEL wq.exit
 *
 * After rewrite:
 *
 *   stmts[init_idx]      = NULL
 *   stmts[label_idx]     = AST_LOOP_COUNTDOWN(trip_lit, body, exit, cont, w8)
 *   stmts[label_idx + 1] = NULL
 *   stmts[label_idx + 2] = NULL
 *   stmts[cont_idx]      = NULL
 *   stmts[step_idx]      = NULL
 *   stmts[back_idx]      = NULL
 *   stmts[back_idx + 1]  = NULL   (marker's walker re-emits exit label)
 *
 * BC clobbers inside the body (calls, asm, critical, nested countdown
 * loops) are wrapped in AST_PRESERVE_BC.
 */

/* TODO: when __preserve_regs lands on Type, read the regset and
   return 1 if BC (or B for djnz) is preserved by the callee. */
static int callee_preserves_bc(Node *call) { (void)call; return 0; }

static void wrap_bc_visit(const AstSlot *slot, void *ctx);

static void wrap_bc_clobbers(Node *body)
{
    if (!body) return;
    ast_for_each_child(body, wrap_bc_visit, NULL);
}

static void wrap_bc_visit(const AstSlot *slot, void *ctx)
{
    Node *n = ast_slot_get(slot);
    if (!n) return;
    int need_wrap = (n->ast_type == AST_FUNC_CALL
                  || n->ast_type == AST_FUNCPTR_CALL
                  || n->ast_type == AST_ASM
                  || n->ast_type == AST_CRITICAL
                  || n->ast_type == AST_LOOP_COUNTDOWN);
    if (need_wrap && !callee_preserves_bc(n)) {
        /* Recurse into children first so any nested clobber inside an
           arg is wrapped too (and lives inside our outer push/pop). */
        ast_for_each_child(n, wrap_bc_visit, ctx);
        ast_slot_set(slot, ast_preserve_bc(n));
        return;
    }
    ast_for_each_child(n, wrap_bc_visit, ctx);
}

/* Peel a single OP_DEREF rvalue wrap if present. */
static Node *peel_deref(Node *n)
{
    if (n && (n->ast_type == OP_DEREF || n->ast_type == AST_DEREF) && n->operand)
        return n->operand;
    return n;
}

/* doexpr() wraps every expression-statement in a single-stmt
   AST_COMPOUND_STMT. Peel through any such singleton-compounds (NULL
   slots from earlier passes are skipped). Returns the inner stmt, or
   the original node if it isn't a singleton. */
static Node *peel_singleton_compound(Node *n)
{
    while (n && n->ast_type == AST_COMPOUND_STMT && n->stmts) {
        Node *single = NULL;
        int len = (int)array_len(n->stmts);
        for (int i = 0; i < len; i++) {
            Node *s = array_get_byindex(n->stmts, i);
            if (!s) continue;
            if (single) return n;  /* >1 non-NULL stmt — not a singleton */
            single = s;
        }
        if (!single) return n;
        n = single;
    }
    return n;
}

/* Extract a sym written by a step expression, returning the step
   direction (+1 / -1) or 0 if not recognisable. */
static int extract_step(Node *step, SYMBOL **out_sym)
{
    if (!step) return 0;
    Node *s = peel_deref(peel_singleton_compound(step));
    int dir = 0;
    if (s->ast_type == OP_POST_INC || s->ast_type == OP_PRE_INC) dir = +1;
    else if (s->ast_type == OP_POST_DEC || s->ast_type == OP_PRE_DEC) dir = -1;
    else return 0;
    Node *op = peel_deref(s->operand);
    if (!op || op->ast_type != AST_LOCAL_VAR) return 0;
    *out_sym = op->sym;
    return dir;
}

typedef struct loop_recognized {
    SYMBOL *iv;
    int   init_value;
    int   bound_value;
    int   trip_count;     /* always positive */
    int   cond_op;
    int   step_dir;

    int   label_idx;      /* AST_LABEL l_condition */
    int   test_idx;       /* AST_TERNARY exit-cond */
    int   body_idx;       /* the body node (single slot) */
    int   cont_label_idx; /* AST_LABEL wq.loop */
    int   step_idx;       /* incr stmt (may be -1 if absent) */
    int   back_jump_idx;  /* AST_JUMP back to l_condition */
    int   exit_label_idx; /* AST_LABEL wq.exit (== back_jump_idx + 1) */
    int   init_idx;       /* preceding OP_ASSIGN or AST_DECL */

    int   exit_label;     /* label number */
    int   cont_label;     /* label number */
    int   init_is_decl;   /* init was AST_DECL (iv scoped to the loop) */
} loop_recognized;

static int try_recognize_loop(array *stmts, int label_idx, loop_recognized *out)
{
    int n = (int)array_len(stmts);
    if (label_idx < 1 || label_idx + 5 >= n) return 0;

    Node *top = array_get_byindex(stmts, label_idx);
    if (!top || top->ast_type != AST_LABEL) return 0;
    int l_condition = top->label;

    Node *test = array_get_byindex(stmts, label_idx + 1);
    if (!test || test->ast_type != AST_TERNARY) return 0;
    if (test->then != NULL) return 0;
    if (!test->els || test->els->ast_type != AST_JUMP) return 0;
    int exit_label = test->els->label;

    /* Locate the back-jump and the continue label between them. */
    int back_jump_idx = -1;
    for (int k = label_idx + 2; k < n; k++) {
        Node *s = array_get_byindex(stmts, k);
        if (!s) continue;
        if (s->ast_type == AST_JUMP && s->label == l_condition) {
            back_jump_idx = k;
            break;
        }
        if (s->ast_type == AST_LABEL && s->label == exit_label)
            return 0;   /* exit before back-jump = malformed */
    }
    if (back_jump_idx < 0) return 0;

    /* The step (incr) sits immediately before the back-jump (modulo
       NULL slots from earlier passes). Walk backward from
       back_jump_idx - 1, skipping NULLs, to find it. */
    int step_idx = -1;
    for (int k = back_jump_idx - 1; k > label_idx + 1; k--) {
        Node *s = array_get_byindex(stmts, k);
        if (s) { step_idx = k; break; }
    }
    if (step_idx < 0) return 0;

    SYMBOL *iv = NULL;
    int step_dir = extract_step(array_get_byindex(stmts, step_idx), &iv);
    if (!iv || step_dir != +1) return 0;
    if (iv->storage != STKLOC) return 0;

    /* Optional continue label immediately before the step. If the
       threading pass dropped it (no `continue` in body → uses==0),
       step is directly preceded by the body. */
    int cont_label_idx = -1;
    for (int k = step_idx - 1; k > label_idx + 1; k--) {
        Node *s = array_get_byindex(stmts, k);
        if (!s) continue;
        if (s->ast_type == AST_LABEL && s->label != l_condition
            && s->label != exit_label) {
            cont_label_idx = k;
        }
        break;     /* first non-NULL backward is either the label or body */
    }

    /* Body span: [label_idx + 2, body_end). v1 requires exactly one
       node in the span. */
    int body_end = (cont_label_idx >= 0) ? cont_label_idx : step_idx;
    int body_idx = -1;
    int body_count = 0;
    for (int k = label_idx + 2; k < body_end; k++) {
        if (array_get_byindex(stmts, k)) {
            body_idx = k;
            body_count++;
        }
    }
    if (body_count != 1) return 0;
    Node *body = array_get_byindex(stmts, body_idx);

    /* Body must not mention iv (the IV-used-in-body case is parked). */
    if (body && subtree_mentions(body, iv)) return 0;

    /* No `break` inside body. */
    if (body && stmt_contains_jump_to(body, exit_label)) return 0;

    /* Cond: `iv < literal`. Only OP_LT for v1. */
    Node *cond = peel_deref(test->cond);
    if (!cond || cond->ast_type != OP_LT) return 0;
    if (!cond->left || !cond->right) return 0;
    Node *lh = peel_deref(cond->left);
    if (!lh || lh->ast_type != AST_LOCAL_VAR || lh->sym != iv) return 0;
    if (cond->right->ast_type != AST_LITERAL) return 0;
    int bound = (int)cond->right->zval;

    /* Init at label_idx - 1: `iv = literal` (OP_ASSIGN or AST_DECL).
       doexpr-wrapped expressions arrive as a singleton compound. */
    int init_idx = label_idx - 1;
    Node *init = peel_singleton_compound(array_get_byindex(stmts, init_idx));
    int init_value = 0;
    int have_init = 0;
    int init_is_decl = 0;
    if (init) {
        if (init->ast_type == OP_ASSIGN && init->left && init->right
            && init->right->ast_type == AST_LITERAL) {
            Node *lhs = peel_deref(init->left);
            if (lhs && lhs->ast_type == AST_LOCAL_VAR && lhs->sym == iv) {
                init_value = (int)init->right->zval;
                have_init = 1;
            }
        } else if (init->ast_type == AST_DECL && init->sym == iv
                && init->declvar && init->declvar->ast_type == AST_LITERAL) {
            init_value = (int)init->declvar->zval;
            have_init = 1;
            init_is_decl = 1;   /* iv declared in the for → scoped to it */
        }
    }
    if (!have_init) return 0;

    int trip = bound - init_value;
    if (trip <= 0) return 0;

    /* Confirm stmts[back_jump_idx + 1] is the exit AST_LABEL. */
    int exit_label_idx = back_jump_idx + 1;
    if (exit_label_idx >= n) return 0;
    Node *maybe_exit = array_get_byindex(stmts, exit_label_idx);
    if (!maybe_exit || maybe_exit->ast_type != AST_LABEL
        || maybe_exit->label != exit_label)
        return 0;

    Node *cont_lbl = (cont_label_idx >= 0)
                   ? array_get_byindex(stmts, cont_label_idx) : NULL;

    out->iv = iv;
    out->init_value = init_value;
    out->bound_value = bound;
    out->trip_count = trip;
    out->cond_op = cond->ast_type;
    out->step_dir = step_dir;
    out->label_idx = label_idx;
    out->test_idx = label_idx + 1;
    out->body_idx = body_idx;
    out->cont_label_idx = cont_label_idx;
    out->step_idx = step_idx;
    out->back_jump_idx = back_jump_idx;
    out->exit_label_idx = exit_label_idx;
    out->init_idx = init_idx;
    out->exit_label = exit_label;
    out->cont_label = cont_lbl ? cont_lbl->label : 0;
    out->init_is_decl = init_is_decl;
    return 1;
}

static int try_reverse_loop(array *stmts, int label_idx)
{
    loop_recognized info;
    if (!try_recognize_loop(stmts, label_idx, &info)) return 0;

    if (info.trip_count == 1) {
        /* One iteration: keep the body, drop the test, step and back-jump.
           The body has no break and does not read iv; a continue label, if
           any, stays and now falls through to the exit. */
        array_set_byindex(stmts, info.init_idx, NULL);
        array_set_byindex(stmts, info.label_idx, NULL);
        array_set_byindex(stmts, info.test_idx, NULL);
        array_set_byindex(stmts, info.step_idx, NULL);
        array_set_byindex(stmts, info.back_jump_idx, NULL);
        if (!info.init_is_decl) {
            Node *iv_lhs = ast_local_var(info.iv, info.iv->name);
            Node *iv_val = ast_literal(info.iv->ctype, (zdouble)info.bound_value);
            Node *iv_restore = ast_binop(OP_ASSIGN, iv_lhs, iv_val);
            iv_restore->type = info.iv->ctype;
            array_set_byindex(stmts, info.exit_label_idx, iv_restore);
        } else {
            array_set_byindex(stmts, info.exit_label_idx, NULL);
        }
        return 1;
    }

    int width8 = (info.trip_count <= 255);
    Type *ctype = width8 ? type_uchar : type_uint;
    Node *counter_init = ast_literal(ctype, (zdouble)info.trip_count);

    Node *body = array_get_byindex(stmts, info.body_idx);
    wrap_bc_clobbers(body);

    Node *marker = ast_loop_countdown(counter_init, body,
                                      info.exit_label,
                                      info.cont_label,
                                      width8);

    array_set_byindex(stmts, info.init_idx, NULL);
    array_set_byindex(stmts, info.label_idx, marker);
    array_set_byindex(stmts, info.test_idx, NULL);
    array_set_byindex(stmts, info.body_idx, NULL);
    if (info.cont_label_idx >= 0)
        array_set_byindex(stmts, info.cont_label_idx, NULL);
    array_set_byindex(stmts, info.step_idx, NULL);
    array_set_byindex(stmts, info.back_jump_idx, NULL);
    /* Restore the induction variable's post-loop value. The original
       `for (iv = init; iv < bound; iv++)` leaves iv == bound on exit; the
       countdown counter is a fresh temp, so without this any later read of
       iv (e.g. `assertEqual(i, 10)`) saw a stale value. Placed at the
       exit-label slot so it builds into the loop's exit BB,
       which the countdown marker already created from info.exit_label. If
       iv is dead afterwards, IR DCE drops the store.
       Skip when iv was declared in the for header (`for (int iv ...)`): it
       is scoped to the loop, so it is never read afterwards AND a reference
       to it past its scope doesn't translate to IR. */
    if (!info.init_is_decl) {
        Node *iv_lhs = ast_local_var(info.iv, info.iv->name);
        Node *iv_val = ast_literal(info.iv->ctype, (zdouble)info.bound_value);
        Node *iv_restore = ast_binop(OP_ASSIGN, iv_lhs, iv_val);
        iv_restore->type = info.iv->ctype;
        array_set_byindex(stmts, info.exit_label_idx, iv_restore);
    } else {
        array_set_byindex(stmts, info.exit_label_idx, NULL);
    }
    return 1;
}

static void rev_walk(Node *node);

static void rev_walk_visit(const AstSlot *slot, void *ctx)
{
    (void)ctx;
    rev_walk(ast_slot_get(slot));
}

static void rev_walk(Node *node)
{
    if (!node) return;
    /* Recurse children first so inner loops get reversed before outer
       attempts to (which never fires for v1 anyway, since outer would
       see the inner loop's wrapped body and reject body-references). */
    ast_for_each_child(node, rev_walk_visit, NULL);
    if (node->ast_type == AST_COMPOUND_STMT) {
        int n = (int)array_len(node->stmts);
        for (int i = 0; i < n; i++) try_reverse_loop(node->stmts, i);
    }
}

Node *ast_loop_reverse(Node *root)
{
    if (root) rev_walk(root);
    return root;
}

/* ----- Truncation pushed down through ring arithmetic ([trunc-push]) ----- */

/*
 * A near pointer is 16 bits, so `p + (i*N + j) * 4` only ever uses the low 16 bits of
 * its index, however wide the index arithmetic is written. Addition, subtraction,
 * multiplication, AND/OR/XOR, negation, complement and a left shift by a constant
 * all give the same low 16 bits whether they run on the full value or on the
 * truncated operands, so the truncation moves down to the leaves and the whole
 * index is computed in 16 bits (a 32x32 multiply becomes a 16x16 one). The same
 * holds for an explicit cast to a 16-bit integer.
 *
 * New nodes are built; the originals are never changed, as parser-built subtrees
 * can be shared (compound assignment reuses its left operand).
 */
static int tp_wide_int(const Node *x)
{
    return x && x->type && kind_is_integer(x->type->kind) && x->type->size > 2;
}

static int tp_ring_root(const Node *x)
{
    if (!tp_wide_int(x)) return 0;
    switch (x->ast_type) {
    case OP_ADD: case OP_SUB: case OP_MULT: case OP_AND: case OP_OR: case OP_XOR:
    case OP_NEG: case OP_COMP: case OP_SSHL: case OP_USHL:
        return 1;
    default:
        return 0;
    }
}

static void tp_place(Node *n, const Node *at, Type *t)
{
    n->type = t;
    n->filename = at->filename;
    n->line = at->line;
    n->level = at->level;
    n->block = at->block;
}

/* x truncated to type t (16 bits). NULL if a leaf cannot be cloned. */
static Node *tp_narrow(Node *x, Type *t)
{
    Node *l, *r, *n;

    if (!x) return NULL;
    if (x->ast_type == AST_LITERAL && tp_wide_int(x))
        return fold_int_literal(x, t, (x->int_literal ? node_int_bits(x) : (uint64_t)(int64_t)x->zval) & 0xFFFFu);
    if (tp_wide_int(x)) {
        switch (x->ast_type) {
        case OP_ADD: case OP_SUB: case OP_MULT: case OP_AND: case OP_OR: case OP_XOR:
            if (!(l = tp_narrow(x->left, t)) || !(r = tp_narrow(x->right, t))) return NULL;
            n = ast_binop(x->ast_type, l, r);
            tp_place(n, x, t);
            return n;
        case OP_SSHL: case OP_USHL:
            if (!x->right || x->right->ast_type != AST_LITERAL || !x->right->type
                || !kind_is_integer(x->right->type->kind)
                || (x->right->int_literal ? node_int_bits(x->right) > 15
                                          : (x->right->zval < 0 || x->right->zval > 15)))
                break;
            if (!(l = tp_narrow(x->left, t)) || !(r = ast_clone(x->right))) return NULL;
            n = ast_binop(x->ast_type, l, r);
            tp_place(n, x, t);
            return n;
        case OP_NEG: case OP_COMP:
            if (!(l = tp_narrow(x->operand, t))) return NULL;
            n = ast_uop(x->ast_type, l);
            tp_place(n, x, t);
            return n;
        case OP_CAST:
            /* a widening cast: its low 16 bits are those of its source */
            if (x->operand && x->operand->type && kind_is_integer(x->operand->type->kind))
                return tp_narrow(x->operand, t);
            break;
        default:
            break;
        }
    } else if (x->type && kind_is_integer(x->type->kind)) {
        /* 8 or 16 bits already: extend to 16 as the source says (the cast keeps
           the signedness of the source, so a signed char is sign-extended) */
        if (x->type->size == t->size && x->type->isunsigned == t->isunsigned) return ast_clone(x);
    }
    if (!(l = ast_clone(x))) return NULL;
    n = ast_cast(t, l);
    tp_place(n, x, t);
    return n;
}

/* A literal whose value is 0..0xFFFF; its value in *v. */
static int tp_lit16(const Node *x, uint32_t *v)
{
    uint64_t b;
    if (!x || x->ast_type != AST_LITERAL || !x->type || !kind_is_integer(x->type->kind)) return 0;
    if (x->int_literal) b = node_int_bits(x);
    else {
        if (x->zval < 0) return 0;
        b = (uint64_t)x->zval;
    }
    if (b > 0xFFFFu) return 0;
    *v = (uint32_t)b;
    return 1;
}

/* x is `e & M` (either side) with M a literal in 0..0xFFFF: the value is below 2^16
   whatever the width of e. Sets *e and *m. */
static int tp_mask16(Node *x, Node **e, Node **lit, uint32_t *m)
{
    if (!tp_wide_int(x) || x->ast_type != OP_AND) return 0;
    if (tp_lit16(x->right, m)) { *e = x->left; *lit = x->right; return 1; }
    if (tp_lit16(x->left, m)) { *e = x->right; *lit = x->left; return 1; }
    return 0;
}

/* The low `bits` bits of x, as a 16-bit value. A right shift by a constant s needs
   only bits s..s+bits-1 of its source, so it narrows when s+bits <= 16. */
static Node *tp_demand(Node *x, Type *t, int bits)
{
    if (x && tp_wide_int(x) && (x->ast_type == OP_SSHR || x->ast_type == OP_USHR)
        && x->right && x->right->ast_type == AST_LITERAL && x->right->type
        && kind_is_integer(x->right->type->kind)) {
        uint32_t s;
        if (tp_lit16(x->right, &s) && (int)s + bits <= 16) {
            Node *l = tp_narrow(x->left, t), *r = ast_clone(x->right), *n;
            if (!l || !r) return NULL;
            n = ast_binop(OP_USHR, l, r);
            tp_place(n, x, t);
            return n;
        }
    }
    return tp_narrow(x, t);
}

/* `e & M` with M <= 0xFFFF as a 16-bit value. */
static Node *tp_narrow_mask(Node *x, Node *e, Node *ml, uint32_t m, Type *t)
{
    int bits = 0;
    Node *l, *lit, *n;
    while ((m >> bits) != 0) bits++;
    if (!(l = tp_demand(e, t, bits))) return NULL;
    lit = fold_int_literal(ml, t, m);
    if (!lit) return NULL;
    n = ast_binop(OP_AND, l, lit);
    tp_place(n, x, t);
    return n;
}

static void tp_walk(Node *node);

static void tp_visit(const AstSlot *slot, void *ctx)
{
    (void)ctx;
    tp_walk(ast_slot_get(slot));
}

static void tp_walk(Node *node)
{
    if (!node) return;
    ast_for_each_child(node, tp_visit, NULL);

    if ((node->ast_type == OP_ADD || node->ast_type == OP_SUB)
        && node->type && node->type->kind == KIND_PTR && node->left && node->right) {
        Node **idx = NULL;
        if (node->left->type && node->left->type->kind == KIND_PTR
            && tp_ring_root(node->right))
            idx = &node->right;
        else if (node->ast_type == OP_ADD && node->right->type
                 && node->right->type->kind == KIND_PTR && tp_ring_root(node->left))
            idx = &node->left;
        if (idx) {
            Node *w = tp_narrow(*idx, type_uint);
            if (w) *idx = w;
        }
    } else if (node->ast_type == OP_CAST && node->type && kind_is_integer(node->type->kind)
               && node->type->size == 2 && tp_ring_root(node->operand)) {
        Node *w = tp_narrow(node->operand, type_uint);
        if (w) node->operand = w;
    } else if (node->ast_type == OP_MULT && tp_wide_int(node) && node->type->size == 4
               && !opt_disabled("mask-mul")) {
        /* both factors below 2^16: the product is a 16x16 -> 32 one (the same bits
           signed or unsigned), which
           [narrow-mul] in ir_build turns into l_mulu_32_16x16 */
        Node *le, *re, *ll, *rl;
        uint32_t lm, rm;
        if (tp_mask16(node->left, &le, &ll, &lm) && tp_mask16(node->right, &re, &rl, &rm)) {
            Node *a = tp_narrow_mask(node->left, le, ll, lm, type_uint);
            Node *b = a ? tp_narrow_mask(node->right, re, rl, rm, type_uint) : NULL;
            int lb = 0, rb = 0;
            while ((lm >> lb) != 0) lb++;
            while ((rm >> rb) != 0) rb++;
            if (a && b && lb + rb <= 16) {
                /* the product is below 2^16 as well: a 16x16 -> 16 multiply, zero-extended */
                Node *m = ast_binop(OP_MULT, a, b), *c;
                tp_place(m, node, type_uint);
                c = ast_cast(node->type, m);
                tp_place(c, node, node->type);
                *node = *c;
            } else if (a && b) {
                node->left = ast_cast(type_ulong, a);
                node->right = ast_cast(type_ulong, b);
                tp_place(node->left, node, type_ulong);
                tp_place(node->right, node, type_ulong);
            }
        }
    }
}

Node *ast_trunc_push(Node *root)
{
    if (root) tp_walk(root);
    return root;
}

/* ----- A wide local read only through 16-bit casts ([demand-narrow]) ----- */

/*
 * `long tmp = a * b;` where every read of tmp is `(unsigned short)tmp`, the form
 * [trunc-push]'s masked-product rewrite leaves, needs only the low 16 bits of its
 * value. The initialiser (or a statement-level assignment) is narrowed the same
 * way, so the multiply is a 16x16 one; the variable keeps its type and receives
 * the zero-extended result, and the bits above 15 are never read.
 */
#define DN_MAXW 6

typedef struct {
    SYMBOL *sym;
    int bad;
    int nw;
    Node **w[DN_MAXW];
} DnScan;

static void dn_scan(Node *n, DnScan *d);

static void dn_visit(const AstSlot *slot, void *ctx)
{
    dn_scan(ast_slot_get(slot), (DnScan *)ctx);
}

static int dn_is_sym_lv(const Node *x, const DnScan *d)
{
    return x && x->ast_type == AST_LOCAL_VAR && x->sym == d->sym;
}

static void dn_write(Node **slot, DnScan *d)
{
    if (d->nw >= DN_MAXW) { d->bad = 1; return; }
    d->w[d->nw++] = slot;
}

static void dn_scan(Node *n, DnScan *d)
{
    if (!n || d->bad) return;
    switch (n->ast_type) {
    case AST_ASM:
        d->bad = 1;
        return;
    case OP_CAST:
        if (n->type && kind_is_integer(n->type->kind) && n->type->size <= 2 && n->operand
            && (n->operand->ast_type == OP_DEREF || n->operand->ast_type == AST_DEREF)
            && dn_is_sym_lv(n->operand->operand, d))
            return;
        break;
    case AST_DECL:
        if (n->sym == d->sym) {
            if (n->declvar) {
                dn_write(&n->declvar, d);
                dn_scan(n->declvar, d);
            }
            return;
        }
        break;
    case AST_COMPOUND_STMT: {
        int cnt = (int)array_len(n->stmts);
        for (int i = 0; i < cnt; i++) {
            Node *st = (Node *)array_get_byindex(n->stmts, i);
            if (st && st->ast_type == OP_ASSIGN && dn_is_sym_lv(st->left, d)) {
                dn_write(&st->right, d);
                dn_scan(st->right, d);
            } else
                dn_scan(st, d);
        }
        return;
    }
    case AST_LOCAL_VAR:
        if (n->sym == d->sym) d->bad = 1;
        return;
    default:
        break;
    }
    ast_for_each_child(n, dn_visit, d);
}

static void dn_decl_visit(const AstSlot *slot, void *ctx);

static void dn_try(SYMBOL *sym, Node *root)
{
    DnScan d;
    memset(&d, 0, sizeof d);
    d.sym = sym;
    dn_scan(root, &d);
    if (d.bad || !d.nw) return;
    for (int i = 0; i < d.nw; i++)
        if (!tp_ring_root(*d.w[i])) return;
    for (int i = 0; i < d.nw; i++) {
        Node *rhs = *d.w[i], *w = tp_narrow(rhs, type_uint), *c;
        if (!w) return;
        c = ast_cast(sym->ctype, w);
        tp_place(c, rhs, sym->ctype);
        *d.w[i] = c;
    }
}

static void dn_decl_walk(Node *n, Node *root);

static void dn_decl_visit(const AstSlot *slot, void *ctx)
{
    dn_decl_walk(ast_slot_get(slot), (Node *)ctx);
}

static void dn_decl_walk(Node *n, Node *root)
{
    if (!n) return;
    if (n->ast_type == AST_DECL && n->sym && n->declvar && n->sym->storage == STKLOC
        && n->sym->ctype && kind_is_integer(n->sym->ctype->kind) && n->sym->ctype->size == 4
        && !n->sym->ctype->isvolatile && !aopt_sym_aliased(n->sym))
        dn_try(n->sym, root);
    ast_for_each_child(n, dn_decl_visit, root);
}

Node *ast_demand_narrow(Node *root)
{
    if (root) dn_decl_walk(root, root);
    return root;
}

Node *ast_opt_run(Node *root)
{
    if (!root) return NULL;
    /* Normalise types first so the passes can inspect node->type for
       signedness, kind, and operator-result types. The strength-reduce
       pass uses these to decide whether `x / 4` can become `x >> 2`
       (only for unsigned). The normaliser is not gated — downstream
       code (and the walker itself) relies on node->type being set. */
    ast_normalize_types(root);
    /* Function-wide address-taken set: CSE synthesis and LICM ask it whether
       a candidate reads something a call or an indirect store can reach. */
    sym_set_init(&aopt_escaped);
    aopt_collect_escaped(root);
    if (!(c_opt_disable & OPT_DISABLE_FOLD)) root = ast_fold_constants(root);
    if (!(c_opt_disable & OPT_DISABLE_PROP)) root = ast_const_propagate(root);
    /* Re-fold: propagation may have created new fully-literal sub-trees
       (e.g. `int x = 5; int y = x + 1;` → `int y = 5 + 1;` → fold to 6). */
    if (!(c_opt_disable & OPT_DISABLE_FOLD)) root = ast_fold_constants(root);
    if (!(c_opt_disable & OPT_DISABLE_SIMPLIFY)) root = ast_simplify_algebraic(root);
    /* Simplification can produce new fully-literal sub-trees (e.g.
       `x == x` → `1`, then an enclosing `!(x==x)` becomes `!(1)` which
       is fold-able). One more fold collapses these. */
    if (!(c_opt_disable & OPT_DISABLE_FOLD)) root = ast_fold_constants(root);
    /* Type-check pass: pure-warning diagnostics for type mismatches
       (signedness, ptr/non-ptr comparisons, ptr+int direction, ptr-ptr
       mismatch, far→near narrowing). Runs after const-prop + fold so
       constant-revealed literal operands silence the warning, matching
       legacy parser semantics. Must run before ast_strength_reduce —
       which rewrites `x/4` to `x>>2` and would hide signedness checks
       on OP_DIV. */
    if (!(c_opt_disable & OPT_DISABLE_TYPECHECK)) ast_typecheck(root);
    /* #231: rewrite `a = a op b` → `a op= b` for bare lvalues. Run
       before strength_reduce so the compound form gets the same
       const-RHS treatment via cg2_compound_assign's *_const helpers. */
    if (!(c_opt_disable & OPT_DISABLE_COMPOUNDIFY)) root = ast_compoundify_assign(root);
    root = ast_bool_step(root);
    if (!(c_opt_disable & OPT_DISABLE_STRENGTH_REDUCE)) root = ast_strength_reduce(root);
    /* A 16-bit pointer index or cast only needs the low 16 bits of wide ring
       arithmetic; narrow it before CSE and LICM see the wider form. */
    if (!opt_disabled("trunc-push")) root = ast_trunc_push(root);
    if (!opt_disabled("demand-narrow")) root = ast_demand_narrow(root);
    /* CSE runs after const-prop / fold / simplify so it operates on
       the maximally-reduced tree. Pure-literal expressions are gone
       by now, so anything CSE catches is genuinely a non-trivial
       computation worth sharing. Stage 1 (binding-based) reuses
       existing locals; stage 2 synthesizes `1cse_<n>` temps for
       shared SEF expressions that have no convenient existing local. */
    if (!(c_opt_disable & OPT_DISABLE_CSE)) root = ast_cse(root);
    if (!(c_opt_disable & OPT_DISABLE_CSE_SYNTH)) root = ast_cse_synthesize(root);
    /* LICM runs after CSE so it sees a maximally-shared body. Hoisting
       a single shared expression is more impactful than hoisting two
       separate copies. Threading hasn't run yet — the loop's
       LABEL/JUMP back-edges are intact for LICM to recognize. */
    if (!(c_opt_disable & OPT_DISABLE_LICM)) root = ast_licm(root);
    /* DSE runs after const-prop / fold / simplify / CSE / LICM because
       those passes frequently *create* dead stores by folding away
       the consumer of an assignment. */
    if (!(c_opt_disable & OPT_DISABLE_DSE)) root = ast_dse(root);
    if (!(c_opt_disable & OPT_DISABLE_DEAD_CODE)) root = ast_dead_code(root);
    /* Threading runs last so it sees the final shape after dead-code
       has dropped post-exit siblings (which would otherwise contain
       jumps that no longer matter). */
    if (!(c_opt_disable & OPT_DISABLE_THREAD_JUMPS)) root = ast_thread_jumps(root);
    /* Threading may drop a label that was previously protecting a
       region from dead-code's post-exit sweep. Re-run dead-code so
       newly-orphaned siblings don't survive. */
    if (!(c_opt_disable & OPT_DISABLE_DEAD_CODE)) root = ast_dead_code(root);
    /* Demote post→pre on step expressions whose value goes unused
       — saves the un-step instruction the walker would otherwise
       emit to recover the OLD value. Common in `for(...; i++)`. */
    if (!(c_opt_disable & OPT_DISABLE_DEMOTE_POSTSTEP)) root = ast_demote_unused_poststep(root);
    /* Loop reversal runs last so the original LABEL/JUMP loop shape is
       intact for threading, dead-code, demote etc. above. */
    if (!(c_opt_disable & OPT_DISABLE_LOOP_REVERSE)) root = ast_loop_reverse(root);
    sym_set_free(&aopt_escaped);
    return root;
}

/* ----- Local constant propagation ----------------------------------- */

/*
 * Conservative single-function constant propagation. Walks the AST
 * top-down keeping a small (SYMBOL* → AST_LITERAL) environment. Uses
 * of a tracked local through OP_DEREF(AST_LOCAL_VAR) are substituted
 * with a clone of the literal.
 *
 * Invalidations:
 *   - assignment to the var (including one nested in an expression)
 *   - pre/post-step on the var
 *   - address-of (`&x`) — once a pointer escapes we can't track writes
 *   - any function call seen anywhere in the tree (might write through
 *     escaped pointers / globals / locals via earlier &x)
 * Nested control structures (if-bodies, loop bodies): the env is passed
 * down by *copy*; modifications inside don't leak back.
 * `&&` / `||`: the left operand always runs. The right runs only when
 * the left does not already decide the result. A write on that right
 * updates the env when the right always runs, and drops the old value
 * when the right might be skipped. A skipped right cannot publish a
 * write into the env.
 * Loops: invalidate everything before entering the body — any var
 * mutated by the loop body would otherwise be propagated wrongly past
 * the first iteration.
 *
 * Statics, volatile, and ports are excluded from tracking. Globals are
 * out of scope: tracking them safely requires aliasing analysis.
 */

typedef struct prop_entry {
    SYMBOL *sym;
    Node   *lit;     /* AST_LITERAL */
} prop_entry;

typedef struct prop_env {
    prop_entry *entries;
    int n;
    int cap;
} prop_env;

static void prop_env_init(prop_env *e) { e->entries = NULL; e->n = 0; e->cap = 0; }

static void prop_env_free(prop_env *e) { if (e->entries) free(e->entries); e->entries = NULL; e->n = 0; e->cap = 0; }

static void prop_env_clone(prop_env *dst, const prop_env *src) {
    dst->n = src->n;
    dst->cap = src->n;
    dst->entries = src->n ? malloc(sizeof(prop_entry) * src->n) : NULL;
    if (src->n) memcpy(dst->entries, src->entries, sizeof(prop_entry) * src->n);
}

static int prop_env_find(const prop_env *e, SYMBOL *sym) {
    for (int i = 0; i < e->n; i++) if (e->entries[i].sym == sym) return i;
    return -1;
}

static Node *prop_env_lookup(const prop_env *e, SYMBOL *sym) {
    int idx = prop_env_find(e, sym);
    return idx >= 0 ? e->entries[idx].lit : NULL;
}

static void prop_env_set(prop_env *e, SYMBOL *sym, Node *lit) {
    int idx = prop_env_find(e, sym);
    if (idx >= 0) {
        e->entries[idx].lit = lit;
        return;
    }
    if (e->n == e->cap) {
        e->cap = e->cap ? e->cap * 2 : 4;
        e->entries = realloc(e->entries, sizeof(prop_entry) * e->cap);
    }
    e->entries[e->n].sym = sym;
    e->entries[e->n].lit = lit;
    e->n++;
}

static void prop_env_remove(prop_env *e, SYMBOL *sym) {
    int idx = prop_env_find(e, sym);
    if (idx < 0) return;
    for (int i = idx; i < e->n - 1; i++) e->entries[i] = e->entries[i+1];
    e->n--;
}

static void prop_env_clear(prop_env *e) { e->n = 0; }

/* Is this symbol eligible for tracking? Locals only, non-static,
   non-volatile, non-port, has a usable type. */
static int prop_eligible(SYMBOL *sym)
{
    if (!sym) return 0;
    if (sym->storage != STKLOC) return 0;
    if (sym->ctype && sym->ctype->isvolatile) return 0;
    if (sym->type == KIND_PORT8 || sym->type == KIND_PORT16) return 0;
    return 1;
}

/* Function-wide set of locals whose address has escaped (an
   AST_ADDR / OP_ADDR of a local appears somewhere in the function).
   Tracked lexically: an indirect store through any pointer
   (`*p = …`, `arr[i] = …`, `*p += …`) invalidates exactly the syms
   in this set, since non-escaped locals are provably non-aliased.
   Set is monotonic within a function — &local can't be "untaken" —
   so it doesn't get cloned with prop_env across if/then/else.
   Initialised at ast_const_propagate entry, freed at exit. */
static sym_set prop_escaped;

static void prop_env_invalidate_escaped(prop_env *e)
{
    if (!prop_escaped.n) return;
    for (int i = e->n - 1; i >= 0; i--) {
        if (sym_set_contains(&prop_escaped, e->entries[i].sym)) {
            for (int j = i; j < e->n - 1; j++) e->entries[j] = e->entries[j+1];
            e->n--;
        }
    }
}

/* Forward decls for the recursive walker. */
static Node *prop_walk(Node *node, prop_env *env, int *had_call_or_escape);

/* A bare local, or a deref of one, names the symbol a store writes. */
static SYMBOL *prop_written_local(Node *lv)
{
    if (!lv) return NULL;
    if (lv->ast_type == AST_LOCAL_VAR) return lv->sym;
    if ((lv->ast_type == OP_DEREF || lv->ast_type == AST_DEREF)
        && lv->operand && lv->operand->ast_type == AST_LOCAL_VAR)
        return lv->operand->sym;
    return NULL;
}

/* Drop tracked values that `n` may store. Used when `n` might not run,
   so a later read must see the real local rather than the old constant. */
static void prop_kill_writes(Node *n, prop_env *env);

static void prop_kill_visit(const AstSlot *slot, void *ctx)
{
    prop_kill_writes(ast_slot_get(slot), (prop_env *)ctx);
}

static void prop_kill_writes(Node *n, prop_env *env)
{
    SYMBOL *sym;

    if (!n) return;
    switch (n->ast_type) {
    case OP_ASSIGN:
    case OP_AADD: case OP_ASUB: case OP_AMULT:
    case OP_ADIV: case OP_AMOD:
    case OP_AAND: case OP_AOR: case OP_AXOR:
    case OP_ASSHR: case OP_ASSHL:
        sym = prop_written_local(n->left);
        if (sym) prop_env_remove(env, sym);
        break;
    case OP_PRE_INC: case OP_POST_INC:
    case OP_PRE_DEC: case OP_POST_DEC:
        sym = prop_written_local(n->operand);
        if (sym) prop_env_remove(env, sym);
        break;
    default:
        break;
    }
    ast_for_each_child(n, prop_kill_visit, env);
}

/* 1 when `n` is a constant, and *truth is its boolean value. */
static int prop_literal_truth(const Node *n, int *truth)
{
    if (!n || n->ast_type != AST_LITERAL) return 0;
    *truth = n->zval != 0;
    return 1;
}

/* `runs` is 1 (always), 0 (never), or -1 (maybe). A maybe-run tree is
   walked on a copy so its stores do not become the value of a skipped
   path. Direct stores then kill the outer value. An indirect store
   only updates the copy, so escaped locals are dropped from the outer
   env after the walk: `&local` is registered during that walk. */
static void prop_walk_side(Node **slot, prop_env *env, int *had, int runs)
{
    prop_env copy;

    if (!slot || !*slot) return;
    if (runs == 1) {
        *slot = prop_walk(*slot, env, had);
        return;
    }
    prop_env_clone(&copy, env);
    *slot = prop_walk(*slot, &copy, had);
    prop_env_free(&copy);
    if (runs < 0) {
        prop_kill_writes(*slot, env);
        prop_env_invalidate_escaped(env);
    }
}

/* Detect things that would invalidate the whole env if seen anywhere
   inside an expression: function calls, address-of-local. We let
   prop_walk track these via the *had_call_or_escape flag during a
   single statement, then act on it once at statement boundary. */

/* Substitute a literal use for a tracked local. The OP_DEREF(LV) shape
   is what rvalue() builds for any local rvalue read. We clone the
   literal so each use has its own node — the fold/simplify passes are
   in-place mutators and shouldn't share substructure. */
static Node *clone_literal(Node *lit)
{
    Node *c = calloc(1, sizeof(Node));
    c->ast_type = AST_LITERAL;
    c->type = lit->type;
    c->zval = lit->zval;
    c->ival = lit->ival;
    c->int_literal = lit->int_literal;
    c->filename = lit->filename;
    c->line = lit->line;
    c->level = lit->level;
    c->block = lit->block;
    return c;
}

/* A read of a tracked local yields the local's DECLARED type, not the
   type of whatever constant was last stored into it. Coerce the stored
   literal to the symbol's type (widen / narrow + signedness) before
   tracking it, reusing the OP_CAST literal fold. Otherwise a narrow
   constant forwarded into a wider use is materialised at the constant's
   width and the use reads the wrong byte count — e.g. `long a = 0xffff`
   (0xffff is a 16-bit unsigned int) then `printf("%ld", a)` pushed a
   2-byte vararg for a %ld. Returns the (re-typed) literal, or NULL when
   it can't be safely retyped (caller then drops it from tracking). */
static Node *coerce_literal_to_sym(Node *lit, SYMBOL *sym)
{
    if (!lit || lit->ast_type != AST_LITERAL) return NULL;
    Type *st = sym ? sym->ctype : NULL;
    if (!st) return lit;
    if (lit->type && lit->type->kind == st->kind
        && !!lit->type->isunsigned == !!st->isunsigned)
        return lit;
    Node *folded = ast_fold_constants(ast_cast(st, lit));
    if (folded && folded->ast_type == AST_LITERAL
        && folded->type && folded->type->kind == st->kind)
        return folded;
    return NULL;                                 /* can't retype → don't track */
}

/* Try to substitute one of the leaf node patterns we know how to
   propagate. Returns the replacement, or NULL if no substitution. */
static Node *try_substitute(Node *node, prop_env *env)
{
    if (!node) return NULL;
    /* OP_DEREF(LOCAL_VAR sym) — the rvalue-load form. */
    if (node->ast_type == OP_DEREF && node->operand
        && node->operand->ast_type == AST_LOCAL_VAR) {
        SYMBOL *sym = node->operand->sym;
        Node *lit = prop_env_lookup(env, sym);
        if (lit) return clone_literal(lit);
    }
    return NULL;
}

static Node *prop_walk(Node *node, prop_env *env, int *had_call_or_escape)
{
    if (!node) return NULL;

    /* Try to substitute first — if this is exactly OP_DEREF(LOCAL_VAR),
       the substitution short-circuits the recursion. */
    Node *sub = try_substitute(node, env);
    if (sub) return sub;

    switch (node->ast_type) {
    case AST_LITERAL:
    case AST_STR_LIT:
    case AST_LOCAL_VAR:
    case AST_GLOBAL_VAR:
    case AST_JUMP:
    case AST_UNDECL:
    case AST_INIT_STATIC:
        return node;

    case AST_LABEL:
        /* A label can be the target of any jump — including back-edges
           from later in the function that reach this point with
           different state. Clear the env: anything tracked from the
           fall-through path may not hold for jump-arrivals. */
        prop_env_clear(env);
        return node;

    case AST_ASM:
    case AST_PREBUILT:
        /* Inline asm is opaque: it can clobber registers, write through
           pointers, modify any local. Treat like a function call —
           mark the flag so the statement walker clears the env. */
        if (had_call_or_escape) *had_call_or_escape = 2;
        return node;

    case AST_FUNC_CALL:
    case AST_FUNCPTR_CALL:
        /* Function call invalidates all tracked vars — but only AFTER
           the call's args/callee have had substitution applied. Mark
           the flag; the caller (statement walker) clears the env. */
        if (node->args) {
            for (int i = 0; i < (int)array_len(node->args); i++) {
                Node *a = array_get_byindex(node->args, i);
                Node *r = prop_walk(a, env, had_call_or_escape);
                if (r != a) array_set_byindex(node->args, i, r);
            }
        }
        if (node->callee) node->callee = prop_walk(node->callee, env, had_call_or_escape);
        if (had_call_or_escape) *had_call_or_escape = 1;
        return node;

    case AST_RETURN:
        if (node->retval) node->retval = prop_walk(node->retval, env, had_call_or_escape);
        return node;

    case AST_COMPOUND_STMT: {
        /* Each compound walks with a fresh-ish env — the caller may
           have pre-populated for outer scope; we modify in place but
           don't undo on exit. The caller wraps with a clone if it
           wants outer scope preserved. */
        if (!node->stmts)
            return node;
        int n = (int)array_len(node->stmts);
        for (int i = 0; i < n; i++) {
            Node *s = array_get_byindex(node->stmts, i);
            int local_had_call = 0;
            Node *r = prop_walk(s, env, &local_had_call);
            if (r != s) array_set_byindex(node->stmts, i, r);

            /* Apply post-statement env updates based on what the stmt did.
               Fold the RHS first — propagation may have substituted a
               literal use which now creates a fully-literal RHS. Without
               this in-line fold, chained props (a=10; b=a+5; c=b*2)
               would only propagate one level deep. */
            if (s) {
                if (s->ast_type == AST_DECL && s->sym && prop_eligible(s->sym)) {
                    if (s->declvar) s->declvar = ast_fold_constants(s->declvar);
                    Node *lit = (s->declvar && s->declvar->ast_type == AST_LITERAL)
                              ? coerce_literal_to_sym(s->declvar, s->sym) : NULL;
                    if (lit) prop_env_set(env, s->sym, lit);
                    else     prop_env_remove(env, s->sym);
                } else if (s->ast_type == OP_ASSIGN && s->left
                           && s->left->ast_type == AST_LOCAL_VAR && s->left->sym) {
                    if (s->right) s->right = ast_fold_constants(s->right);
                    Node *lit = (s->right && s->right->ast_type == AST_LITERAL
                                 && prop_eligible(s->left->sym))
                              ? coerce_literal_to_sym(s->right, s->left->sym) : NULL;
                    if (lit) prop_env_set(env, s->left->sym, lit);
                    else     prop_env_remove(env, s->left->sym);
                } else if ((s->ast_type == OP_AADD || s->ast_type == OP_ASUB
                            || s->ast_type == OP_AMULT || s->ast_type == OP_ADIV
                            || s->ast_type == OP_AMOD || s->ast_type == OP_AAND
                            || s->ast_type == OP_AOR  || s->ast_type == OP_AXOR
                            || s->ast_type == OP_ASSHR || s->ast_type == OP_ASSHL)
                           && s->left && s->left->ast_type == AST_LOCAL_VAR
                           && s->left->sym) {
                    prop_env_remove(env, s->left->sym);
                }
            }

            /* Function-call inside the stmt: clear all (any local could
               have been mutated through an earlier &x escape we missed,
               or via a pointer parameter). */
            if (local_had_call == 1 && !opt_disabled("prop-over-call")) {
                /* A call cannot write a local whose address never escaped. */
                for (int q = env->n - 1; q >= 0; q--)
                    if (aopt_sym_aliased(env->entries[q].sym))
                        prop_env_remove(env, env->entries[q].sym);
            } else if (local_had_call) prop_env_clear(env);
        }
        return node;
    }

    case AST_IF:
    case AST_TERNARY: {
        /* Cond evaluates in current env. Then/else are alternatives —
           run each on a copy of the env so they don't poison each
           other; after the join, conservatively keep only the
           intersection... too complex. Simpler: invalidate everything
           after the if. */
        if (node->cond) node->cond = prop_walk(node->cond, env, had_call_or_escape);
        prop_env then_env, else_env;
        prop_env_clone(&then_env, env);
        prop_env_clone(&else_env, env);
        if (node->then) node->then = prop_walk(node->then, &then_env, had_call_or_escape);
        if (node->els)  node->els  = prop_walk(node->els,  &else_env, had_call_or_escape);
        prop_env_free(&then_env);
        prop_env_free(&else_env);
        /* After the join, conservatively clear: either branch may have
           mutated tracked vars. */
        prop_env_clear(env);
        return node;
    }

    case AST_SWITCH:
        if (node->sw_expr) node->sw_expr = prop_walk(node->sw_expr, env, had_call_or_escape);
        if (node->sw_body) {
            prop_env body_env;
            prop_env_clone(&body_env, env);
            node->sw_body = prop_walk(node->sw_body, &body_env, had_call_or_escape);
            prop_env_free(&body_env);
        }
        prop_env_clear(env);
        return node;

    case AST_SWITCH_CASE:
        if (node->sw_value) node->sw_value = prop_walk(node->sw_value, env, had_call_or_escape);
        return node;

    case AST_DECL:
        if (node->declvar) node->declvar = prop_walk(node->declvar, env, had_call_or_escape);
        return node;

    case AST_INIT_LIST:
        for (int i = 0; i < (int)array_len(node->stmts); i++) {
            Node *e = array_get_byindex(node->stmts, i);
            Node *r = prop_walk(e, env, had_call_or_escape);
            if (r != e) array_set_byindex(node->stmts, i, r);
        }
        return node;

    case AST_CRITICAL:
        if (node->operand) node->operand = prop_walk(node->operand, env, had_call_or_escape);
        return node;

    case OP_ADDR: case AST_ADDR:
        /* `&local` — the address escapes. Invalidate that var, and
           remember the escape function-wide so subsequent indirect
           stores can selectively invalidate this sym (and only the
           syms that are actually aliasable). */
        if (node->operand && node->operand->ast_type == AST_LOCAL_VAR
            && node->operand->sym) {
            prop_env_remove(env, node->operand->sym);
            sym_set_add(&prop_escaped, node->operand->sym);
        }
        if (node->operand) node->operand = prop_walk(node->operand, env, had_call_or_escape);
        return node;

    case OP_PRE_INC: case OP_POST_INC: case OP_PRE_DEC: case OP_POST_DEC:
        /* Mutating step on a tracked local: invalidate. */
        if (node->operand && node->operand->ast_type == AST_LOCAL_VAR
            && node->operand->sym) {
            prop_env_remove(env, node->operand->sym);
        }
        if (node->operand) node->operand = prop_walk(node->operand, env, had_call_or_escape);
        return node;

    case OP_DEREF:
    case AST_DEREF:
    case OP_NEG: case OP_COMP: case OP_LNEG:
    case OP_CAST: case OP_SIZEOF:
        if (node->operand) node->operand = prop_walk(node->operand, env, had_call_or_escape);
        return node;

    case OP_ASSIGN:
        /* RHS first (uses the OLD env), then LHS (which may have
           sub-expressions). The post-statement update in the
           AST_COMPOUND_STMT handler captures the effect for bare
           LV/GV LHS. For complex LHS (OP_DEREF — `*p = X`,
           `arr[i] = X`, `s->m = X`) an aliasing pointer may write
           to any escaped local; invalidate them all from env. */
        if (node->right) node->right = prop_walk(node->right, env, had_call_or_escape);
        if (node->left)  node->left  = prop_walk(node->left,  env, had_call_or_escape);
        if (node->left && (node->left->ast_type == OP_DEREF
                        || node->left->ast_type == AST_DEREF)) {
            prop_env_invalidate_escaped(env);
        }
        /* A nested `n = 3` is not a statement, so the compound handler
           never sees it. Record it here. A short-circuit walk that might
           skip this store uses a copy of the env and then kills `n`. */
        if (node->left && node->left->ast_type == AST_LOCAL_VAR && node->left->sym) {
            Node *lit = NULL;

            if (node->right) node->right = ast_fold_constants(node->right);
            if (node->right && node->right->ast_type == AST_LITERAL
                && prop_eligible(node->left->sym))
                lit = coerce_literal_to_sym(node->right, node->left->sym);
            if (lit) prop_env_set(env, node->left->sym, lit);
            else     prop_env_remove(env, node->left->sym);
        }
        return node;

    case OP_ANDAND:
    case OP_OROR: {
        /* Left always runs. Right runs only when left does not settle
           the operator: true settles `||`, false settles `&&`. */
        int truth = 0, known, runs;

        if (node->left)
            node->left = prop_walk(node->left, env, had_call_or_escape);
        known = prop_literal_truth(node->left, &truth);
        if (!known)
            runs = -1;
        else if (node->ast_type == OP_ANDAND)
            runs = truth ? 1 : 0;
        else
            runs = truth ? 0 : 1;
        prop_walk_side(&node->right, env, had_call_or_escape, runs);
        return node;
    }

    case OP_AADD: case OP_ASUB: case OP_AMULT:
    case OP_ADIV: case OP_AMOD:
    case OP_AAND: case OP_AOR:  case OP_AXOR:
    case OP_ASSHR: case OP_ASSHL:
        /* Compound assigns. The LHS in sccz80 is `OP_DEREF(X)` for
           every form — bare local has X = AST_LOCAL_VAR, complex
           has X = AST_LOCAL_VAR-pointer / OP_ADD(arr, idx) / etc.
           Bare-LV path: invalidate that sym only. Complex path:
           indirect store may alias any escaped local — invalidate
           the escape set. Substituting the LHS itself would replace
           the lvalue with a literal and break codegen, so the LHS
           walk is skipped. */
        if (node->right) node->right = prop_walk(node->right, env, had_call_or_escape);
        if (node->left && node->left->ast_type == OP_DEREF
            && node->left->operand
            && node->left->operand->ast_type == AST_LOCAL_VAR
            && node->left->operand->sym) {
            prop_env_remove(env, node->left->operand->sym);
        } else if (node->left && (node->left->ast_type == OP_DEREF
                               || node->left->ast_type == AST_DEREF)) {
            /* The address expression can have effects of its own: in
               `a[i++] += x` the step must still invalidate i. Walk it the way
               OP_ASSIGN walks its left side; only the DEREF itself stays. */
            if (node->left->operand)
                node->left->operand = prop_walk(node->left->operand, env, had_call_or_escape);
            prop_env_invalidate_escaped(env);
        }
        return node;

    default:
        if (node->left)    node->left    = prop_walk(node->left,    env, had_call_or_escape);
        if (node->right)   node->right   = prop_walk(node->right,   env, had_call_or_escape);
        if (node->operand) node->operand = prop_walk(node->operand, env, had_call_or_escape);
        return node;
    }
}

Node *ast_const_propagate(Node *root)
{
    if (!root) return NULL;
    prop_env env;
    prop_env_init(&env);
    sym_set_init(&prop_escaped);
    int dummy = 0;
    Node *r = prop_walk(root, &env, &dummy);
    prop_env_free(&env);
    sym_set_free(&prop_escaped);
    return r;
}


/* True if the expression reads a local or parameter, reads memory, or calls something: the
   values an initialiser for an automatic object may use but a static one may not. A read
   under & is an address constant (`&g`, `&h[1]`), not a run-time value. Used to tell a
   runtime initialiser from a constant one. */
struct runtime_ctx {
    int found;
    int in_addr;
};

static void ast_runtime_visit(const AstSlot *slot, void *ctx)
{
    Node               *n = ast_slot_get(slot);
    struct runtime_ctx *rc = ctx;
    int                 was_addr;

    if (!n || rc->found) return;
    switch (n->ast_type) {
    case AST_LOCAL_VAR:
    case AST_FUNC_CALL:
    case AST_FUNCPTR_CALL:
        rc->found = 1;
        return;
    case OP_DEREF:
        if (!rc->in_addr) {
            rc->found = 1;
            return;
        }
        break;
    default:
        break;
    }
    was_addr = rc->in_addr;
    if (n->ast_type == OP_ADDR)
        rc->in_addr = 1;
    ast_for_each_child(n, ast_runtime_visit, ctx);
    rc->in_addr = was_addr;
}

int ast_needs_runtime(Node *n)
{
    struct runtime_ctx rc = { 0, 0 };

    if (!n) return 0;
    ast_runtime_visit(&(AstSlot){ .direct = &n }, &rc);
    return rc.found;
}


/* True if the expression reads or names the local `sym`. */
struct reads_sym_ctx {
    SYMBOL *sym;
    int     found;
};

static void ast_reads_sym_visit(const AstSlot *slot, void *ctx)
{
    Node                *n = ast_slot_get(slot);
    struct reads_sym_ctx *rc = ctx;

    if (!n || rc->found) return;
    if (n->ast_type == AST_LOCAL_VAR && n->sym == rc->sym) {
        rc->found = 1;
        return;
    }
    ast_for_each_child(n, ast_reads_sym_visit, ctx);
}

int ast_reads_sym(Node *n, SYMBOL *sym)
{
    struct reads_sym_ctx rc = { sym, 0 };

    if (!n || !sym) return 0;
    ast_reads_sym_visit(&(AstSlot){ .direct = &n }, &rc);
    return rc.found;
}


/* ---- helpers for rewriting an update of a bool lvalue ---- */

static void ast_side_effect_visit(const AstSlot *slot, void *ctx)
{
    Node *n = ast_slot_get(slot);
    int  *found = ctx;

    if (!n || *found) return;
    switch (n->ast_type) {
    case OP_ASSIGN: case OP_PRE_INC: case OP_PRE_DEC: case OP_POST_INC: case OP_POST_DEC:
    case OP_AMULT: case OP_ADIV: case OP_AMOD: case OP_AADD: case OP_ASUB:
    case OP_AOR: case OP_AAND: case OP_AXOR: case OP_ASSHR: case OP_ASSHL:
    case AST_FUNC_CALL: case AST_FUNCPTR_CALL: case AST_ASM:
        *found = 1;
        return;
    default:
        break;
    }
    ast_for_each_child(n, ast_side_effect_visit, ctx);
}

/* True if evaluating the expression could change something */
int ast_has_side_effects(Node *n)
{
    int found = 0;

    if (!n) return 0;
    ast_side_effect_visit(&(AstSlot){ .direct = &n }, &found);
    return found;
}

static Node *ast_clone_rec(Node *n, int *fail);

static void ast_clone_visit(const AstSlot *slot, void *ctx)
{
    int *fail = ctx;

    if (!slot->direct) {            /* a list of nodes: not copied */
        *fail = 1;
        return;
    }
    if (*slot->direct)
        *slot->direct = ast_clone_rec(*slot->direct, fail);
}

static Node *ast_clone_rec(Node *n, int *fail)
{
    Node *c = malloc(sizeof(*c));

    *c = *n;
    ast_for_each_child(c, ast_clone_visit, fail);
    return c;
}

/* A private copy of a side-effect free expression tree, or NULL if the tree
   has children this cannot copy. */
Node *ast_clone(Node *n)
{
    int fail = 0;
    Node *c;

    if (!n) return NULL;
    c = ast_clone_rec(n, &fail);
    return fail ? NULL : c;
}
