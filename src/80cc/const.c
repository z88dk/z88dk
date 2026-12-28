/* Constant evaluation: numbers, strings, sizeof, offsetof, float encoding */

#include "ccdefs.h"
#include "tokeniser.h"

#include <math.h>
#include "utlist.h"

static Type *get_member(Type *tag);


typedef struct elem_s {
    struct elem_s *next;
    Kind           kind;
    int            written;
    int            litlab;
    const char    *section;     /* where it is written */
    zdouble        value;
    unsigned char  fa[MAX_MANTISSA_SIZE + 1];      /* The parsed representation */
    char           str[60];    /* A raw string version */
} elem_t;

struct fp_decomposed {
    uint8_t   exponent;
    uint8_t   sign;
    uint8_t   mantissa[MAX_MANTISSA_SIZE + 1];
};

static elem_t    *bigconst_queue = NULL;


static int  pstr(LVALUE *lval);

/* A string literal as read_string() gives it */
typedef struct {
    unsigned char *text;
    int            len;         /* bytes, without the NUL */
    int            esize;       /* bytes of an element */
    char           prefix;      /* L, u, U or 0 */
    char           u8;
} StrLit;

static int  tstr(int32_t *val, StrLit *s);
static Type *string_elem_type(const StrLit *s);
static int  fnumber(LVALUE *val);
static int  number(LVALUE *lval);

static void dofloat_ieee(double raw, unsigned char fa[]);
static void dofloat_ieee16(double raw, unsigned char fa[]);
static void dofloat_z80(double raw, unsigned char fa[]);
static void dofloat_mbfs(double raw, unsigned char fa[]);
static void dofloat_mbf40(double raw, unsigned char fa[]);
static void dofloat_mbf64(double raw, unsigned char fa[]);
static void dofloat_am9511(double raw, unsigned char fa[]);
static void decompose_float(double raw, struct fp_decomposed *fs);


int constant(LVALUE* lval)
{
    StrLit str;
    int32_t val;
    lval->val_type = KIND_INT;
    lval->ltype = type_int;
    lval->is_const = 1; /* assume constant will be found */
    if (fnumber(lval)) {
        lval->flags = FLAGS_NONE;
        lval->node = ast_literal(lval->ltype, lval->const_val);
        return (1);
    } else if (number(lval) || pstr(lval)) {
        lval->node = lval->int_const_valid
                   ? ast_literal_int(lval->ltype, lval->int_const_val)
                   : ast_literal(lval->ltype, lval->const_val);
        return (1);
    } else if (tstr(&val, &str)) {
        Type *elem = string_elem_type(&str);

        lval->const_val = val;
        lval->is_const = 0; /* string address not constant */
        lval->ltype = make_pointer(elem);
        lval->ptr_type = elem->kind;
        lval->val_type = KIND_INT;
        lval->flags = FLAGS_NONE;
        lval->node = ast_str_lit((int)val);
        lval->node->ival = str.len / str.esize + 1;       /* elements, for the type of &"ab" */
        if (str.u8 || str.prefix) lval->node->type = lval->ltype;     /* C23: u8"" is char8_t[], char8_t being unsigned char */
        return (1);
    }
    lval->is_const = 0;
    return (0);
}

/* Parse a float / fixed-point literal from TK_FLOAT, consuming leading +/-
   (number() would otherwise eat the sign and strand the parser). lptr is
   restored on any other token so number() / pstr() can still take it. */
int fnumber(LVALUE *lval)
{
    int klptr = lptr;
    int minus = 1;
    int k;
    do {
        k = 0;
        if (cmatch('+')) k = 1;
        if (cmatch('-')) { minus = -minus; k = 1; }
    } while (k);

    if (tk_peek_kind_at_lptr() != TK_FLOAT) {
        lptr = klptr;
        return 0;
    }

    Token *tok = tk_peek(current_tokeniser, 0);
    int span = tok->source_end - tok->source_start;
    double v = (double)tok->fval * minus;
    int fkind = tok->fkind;
    lptr += span;
    tk_consume(current_tokeniser);

    lval->const_val = v;
    lval->val_type = fkind;
    switch (fkind) {
    case KIND_FLOAT16: lval->ltype = type_float16; break;
    case KIND_ACCUM16: lval->ltype = type_accum16; break;
    case KIND_ACCUM32: lval->ltype = type_accum32; break;
    default:           lval->ltype = type_double;  break;
    }
    lval->is_const = 1;
    return 1;
}


/* Parse an integer literal from TK_NUMBER (any base; suffix and kind are
   settled by the tokeniser). Consumes a leading +/- at the character level
   so `-42` is one literal. */
int number(LVALUE *lval)
{
    int minus = 1;
    int k;

    do {
        k = 0;
        if (cmatch('+')) k = 1;
        if (cmatch('-')) { minus = -minus; k = 1; }
    } while (k);

    if (tk_peek_kind_at_lptr() != TK_NUMBER)
        return 0;

    Token *tok = tk_peek(current_tokeniser, 0);
    int span = tok->source_end - tok->source_start;
    int64_t value = tok->num.value;
    int isunsigned = tok->num.isunsigned;
    int tok_kind = tok->num.kind;
    int tok_base = tok->num.base;
    lptr += span;
    tk_consume(current_tokeniser);

    if (minus < 0) value = -value;
    lval->const_val = value;
    lval->int_const_val = (uint64_t)value;
    lval->int_const_valid = 1;

    /* Magnitude-based typing, matches legacy behaviour.  Use the token's
       exact integer value here: const_val is a zdouble and may not represent
       every 64-bit integer on hosts where long double is double. */
    lval->val_type = KIND_CHAR;
    if (value >= 256 || value < -127)
        lval->val_type = KIND_INT;
    if (value >= 65536 || value < -32767)
        lval->val_type = KIND_LONG;
    if (value > UINT32_MAX || value < INT32_MIN) {
        lval->val_type = KIND_LONGLONG;
    }
    /* `5L` keeps KIND_LONG even though magnitude says CHAR. The tokeniser
       also ranks an unsuffixed decimal outside signed int as long, so
       `32768` is long. `32768U` and `0x8000` stay unsigned int. */
    if (tok_kind >= KIND_LONG && tok_kind > lval->val_type)
        lval->val_type = tok_kind;
    if (tok_base == 10 && !isunsigned && lval->val_type == KIND_INT
        && value > 32767)
        lval->val_type = KIND_LONG;
    /* C integer-constant rule: an unsuffixed HEX/OCTAL/BINARY constant whose
       value exceeds the SIGNED range of its size class takes the corresponding
       UNSIGNED type (decimal stays signed and widens instead). Without this,
       e.g. 0x80000001 became signed `long` and sign-extended in const-fold —
       `3 * 0x2AAAAAAB == 0x80000001` folded to false. Only the non-negated
       literal path (minus>=0); the legacy embedded-minus path stays signed.

       Test the magnitude against the EXACT parsed integer (`value`), never
       (uint64_t)const_val: const_val is a long double, and casting a negative
       / out-of-range long double to uint64_t is UB that diverges by host
       (x86 yields the integer-indefinite 0x8000…, ARM saturates to 0), which
       made the typing — and any signed-vs-logical const-fold keyed off it —
       host-dependent. Exclude KIND_LONGLONG: a full-width 64-bit constant
       stays signed unless U-suffixed (so e.g.
       `0x8000000000000000LL >> 1` arithmetic-shifts like the signed runtime). */
    if (!isunsigned && tok_base != 10 && minus >= 0
        && lval->val_type != KIND_LONGLONG) {
        uint64_t smax = (lval->val_type == KIND_INT) ? 32767u : 2147483647ULL;
        if ((uint64_t)value > smax)
            isunsigned = 1;
    }
    lval->is_const = 1;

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
    return (1);
}

int pstr(LVALUE *lval)
{
    lval->val_type = KIND_INT;
    lval->ltype = c_default_unsigned ? type_uint : type_int;

    if (tk_peek_kind_at_lptr() != TK_CHAR)
        return 0;
    Token *tok = tk_peek(current_tokeniser, 0);
    int span = tok->source_end - tok->source_start;
    lptr += span;
    tk_consume(current_tokeniser);
    lval->const_val = tok->num.value;
    if (tok->str_wide) {
        lval->ltype = tok->str_prefix == 'L' ? type_int : tok->str_prefix == 'u' ? type_uint : type_ulong;
        lval->val_type = lval->ltype->kind;
    } else if (tok->num.kind == KIND_INT) {     /* 'ab' */
        lval->const_val = c_default_unsigned ? (double)(uint16_t)tok->num.value : tok->num.value;
    } else if (tok->num.isunsigned) {
        /* u8'x' is an unsigned char */
        lval->val_type = KIND_CHAR;
        lval->ltype = type_uchar;
    }
    return 1;
}

/* Read a string literal. Adjacent literals concatenate across lines; the tokeniser only
   joins them within one fed line, so walk the TK_STRING tokens here. If one is wide, all
   of it is. The buffer is good until the next call and ends in a NUL element. */
static int read_string(StrLit *s)
{
    static unsigned char *buf;
    static int            room;

    if (tk_peek_kind_at_lptr() != TK_STRING)
        return 0;
    memset(s, 0, sizeof(*s));
    s->esize = 1;
    do {
        Token *tok = tk_peek(current_tokeniser, 0);
        int    span = tok->source_end - tok->source_start;

        if (s->len + tok->text_len * 4 + 4 > room || s->len * 4 + 4 > room) {
            room = (s->len + tok->text_len) * 4 + 256;
            buf = REALLOC(buf, room);
        }
        if (tok->str_u8) s->u8 = 1;
        if (tok->str_wide && s->esize == 1) {
            unsigned char *narrow = malloc(s->len + 1);

            memcpy(narrow, buf, s->len);
            s->esize = tok->str_wide;
            s->prefix = tok->str_prefix;
            s->len = tk_widen(buf, narrow, s->len, s->esize);
            free(narrow);
        } else if (tok->str_wide && tok->str_prefix != s->prefix)
            errorfmt("String literals with different prefixes cannot be joined", 1);
        if (s->esize > 1 && !tok->str_wide)
            s->len += tk_widen(buf + s->len, (unsigned char *)tok->text, tok->text_len, s->esize);
        else {
            memcpy(buf + s->len, tok->text, tok->text_len);
            s->len += tok->text_len;
        }
        lptr += span;
        tk_consume(current_tokeniser);
    } while (tk_peek_kind_at_lptr() == TK_STRING);
    memset(buf + s->len, 0, s->esize);
    s->text = buf;
    return 1;
}

/* The type of an element: wchar_t is int, char16_t and char32_t are unsigned */
static Type *string_elem_type(const StrLit *s)
{
    if (s->prefix)
        return s->prefix == 'L' ? type_int : s->prefix == 'u' ? type_uint : type_ulong;
    return c_default_unsigned || s->u8 ? type_uchar : type_char;
}

/* The size of an element if the value of `n` is a wide string that no cast has converted, or 0.
   Sets *array for the address of the whole array, `&L"ab"`. */
static int wide_string_value(Node *n, int *array)
{
    int size;

    if (n == NULL)
        return 0;
    switch (n->ast_type) {
    case AST_STR_LIT:
        return n->type && n->type->ptr && n->type->ptr->size > 1 ? n->type->ptr->size : 0;
    case OP_ADDR:
        if (n->operand && n->operand->ast_type == AST_STR_LIT)
            *array = 1;
        else if (n->operand && n->operand->ast_type == OP_DEREF)
            return wide_string_value(n->operand->operand, array);
        return wide_string_value(n->operand, array);       /* an element is its address already */
    case OP_ADD:
    case OP_SUB:
        size = wide_string_value(n->left, array);
        return size ? size : wide_string_value(n->right, array);
    case AST_TERNARY:
        size = wide_string_value(n->then, array);
        return size ? size : wide_string_value(n->els, array);
    case AST_COMPOUND_STMT:      /* a comma expression */
        return array_len(n->stmts) ? wide_string_value(array_get_byindex(n->stmts, array_len(n->stmts) - 1), array) : 0;
    default:
        return 0;
    }
}

/* Is `value` a wide string, and `type` a pointer that does not point to its elements? */
int wide_string_mismatch(Type *type, Node *value)
{
    int   array = 0, size;
    Type *to;

    if (type == NULL || !ispointer(type) || (size = wide_string_value(value, &array)) == 0)
        return 0;
    to = type->ptr;
    if (to == NULL || to->kind == KIND_VOID)
        return 0;
    if (array) {
        if (to->kind != KIND_ARRAY)
            return 1;
        to = to->ptr;
    }
    return to == NULL || !kind_is_integer(to->kind) || to->size != size;
}

/* Read a string literal into the pool and merge it with an identical earlier one */
static int tstr(int32_t *val, StrLit *s)
{
    if (!read_string(s))
        return 0;
    if (s->len + s->esize > FNMAX) {
        s->len = (FNMAX - s->esize) / s->esize * s->esize;
        memset(s->text + s->len, 0, s->esize);
    }
    return storeq(s->len + s->esize, s->text, val);
}

/* The literal pool in parts, one for each run of literals read under the same #pragma constseg. A part has a
   label of its own, and is written to its own section. Offsets are those of the whole pool. */
typedef struct {
    int         start;          /* index into litq */
    int         label;
    const char *section;
} LitPart;
static LitPart *lit_parts;
static int      n_lit_parts, cap_lit_parts;

/* The part that a new literal goes to */
static void lit_open_part(void)
{
    const char *section = intern_section(c_rodata_section);

    while (n_lit_parts > 1 && lit_parts[n_lit_parts - 1].start >= litptr)
        n_lit_parts--;                  /* nothing in it, or taken back */
    if (n_lit_parts) {
        LitPart *last = &lit_parts[n_lit_parts - 1];

        if (last->section == section)
            return;
        if (last->start >= litptr) {
            last->section = section;
            return;
        }
    }
    if (n_lit_parts == cap_lit_parts) {
        cap_lit_parts = cap_lit_parts ? cap_lit_parts * 2 : 8;
        lit_parts = REALLOC(lit_parts, cap_lit_parts * sizeof(*lit_parts));
    }
    lit_parts[n_lit_parts].start = litptr;
    lit_parts[n_lit_parts].label = n_lit_parts ? getlabel() : litlab;
    lit_parts[n_lit_parts].section = section;
    n_lit_parts++;
}

/* The label of the part that holds the literal at `offs` */
int lit_label(int offs)
{
    int i = n_lit_parts - 1;

    while (i > 0 && lit_parts[i].start - 1 > offs)
        i--;
    return i < 0 ? litlab : lit_parts[i].label;
}

/* Where the part with that label starts */
int lit_base(int label)
{
    int i;

    for (i = 0; i < n_lit_parts; i++)
        if (lit_parts[i].label == label)
            return lit_parts[i].start - 1;
    return 0;
}

void write_literals(void)
{
    int i;

    for (i = 0; i < n_lit_parts; i++) {
        int end = i + 1 < n_lit_parts ? lit_parts[i + 1].start : litptr;

        dumplits(0, lit_parts[i].section, end - lit_parts[i].start, lit_parts[i].label, litq + lit_parts[i].start);
    }
}

/* Literal queue indices start at 1 internally (miniprintf scan relies on it)
   and at 0 in the asm. */
int storeq(int length, unsigned char* queue, int32_t* val)
{
    int j, k, part;
    k = length;
    lit_open_part();
    for (part = 0; part < n_lit_parts; part++) {
        int end = part + 1 < n_lit_parts ? lit_parts[part + 1].start : litptr;

        if (lit_parts[part].section != lit_parts[n_lit_parts - 1].section)
            continue;
        for (j = lit_parts[part].start; j + k <= end; j++) {
            /* the whole of it: a literal can hold a NUL */
            if (memcmp(queue, litq + j, k) == 0) {
                *val = j - 1;
                return (1);
            }
        }
    }
    *val = (int32_t)litptr - 1;
    for (j = 0; j < k; j++) {
        if ((litptr + 1) >= FNMAX) {
            errorfmt("Literal Queue Overflow", 1);
        }
        *(litq + litptr) = *(queue + j);
        litptr++;
    }
    return (k);
}

/* Read a string literal into glbq for an initialiser. Returns the number of elements
   without the NUL, or -1 if there is none; `esize` is the size of one. */
int qstr(double *val, int *esize)
{
    StrLit s;

    if (!read_string(&s))
        return -1;
    *val = gltptr;
    if (esize)
        *esize = s.esize;
    if (gltptr + s.len + s.esize >= LITMAX)
        errorfmt("Literal Queue Overflow", 1);
    memcpy(glbq + gltptr, s.text, s.len + s.esize);
    gltptr += s.len + s.esize;
    return s.len / s.esize;
}

/* store integer i of size size bytes in global var literal queue */
void stowlit(int value, int size)
{
    if ((gltptr + size) >= LITMAX) {
        errorfmt("Literal Queue Overflow", 1);
    }
    putint(value, glbq + gltptr, size);
    gltptr += size;
}

/* Perform an offsetof(structure, member) */
void offset_of(LVALUE *lval)
{
    char   struct_name[NAMESIZE];
    char   memb_name[NAMESIZE];
    char   foundit = 0;

    memb_name[0] = struct_name[0] = 0;
    needchar('(');
    swallow(KW_STRUCT);
    if ( symname(struct_name) ) {
        needchar(',');
        if ( symname(memb_name) ) {
            Type* tag = find_tag(struct_name);

            /* Consider typedefs */
            if ( tag == NULL ) {
                SYMBOL *ptr;
                
                if ((ptr = find_visible(struct_name)) != NULL) {
                    if ( ispointer(ptr->ctype) && ptr->ctype->ptr->kind == KIND_STRUCT ) {
                        tag = ptr->ctype->ptr->tag;
                    } else if ( ptr->ctype->kind == KIND_STRUCT ) {
                        tag = ptr->ctype->tag;
                    }
                }
            }
            if ( tag != NULL ) {
                Type *member = find_tag_field(tag, memb_name);

                if ( member != NULL ) {
                    foundit = 1;
                    lval->const_val = member->offset;
                }
            }
        }
    }
    needchar(')');
    if ( foundit ) {
        lval->is_const = 1;
        lval->ltype = type_uint;
        lval->val_type = KIND_INT;
        /* Build an AST literal so the offset is a foldable node
           (e.g. `__builtin_offsetof(S,f) + 10`). */
        lval->node = ast_literal(lval->ltype, lval->const_val);
    } else {
        errorfmt("Cannot evaluate __builtin_offsetof(%s,%s)", 1, strlen(struct_name) ? struct_name : "<unknown>", strlen(memb_name) ? memb_name : "<unknown>");
    }


}

/* __builtin_types_compatible_p(type, type): 1 when the two types are the same,
   0 otherwise. A pointer and an array are different types here, unlike in
   type_matches. */
void types_compatible_p(LVALUE *lval)
{
    Type *t1 = NULL, *t2 = NULL;

    needchar('(');
    t1 = parse_expr_type();
    needchar(',');
    t2 = parse_expr_type();
    needchar(')');
    if (t1 == NULL || t2 == NULL)
        errorfmt("__builtin_types_compatible_p needs two types", 1);
    lval->const_val = t1 && t2 && t1->kind == t2->kind && type_matches(t1, t2);
    lval->is_const = 1;
    lval->val_type = KIND_INT;
    lval->ptr_type = KIND_NONE;
    lval->ltype = type_int;
    lval->node = ast_literal(lval->ltype, lval->const_val);
}

/* Two types are the same for _Generic: the same kind, qualifiers and bool-ness, and
   type_matches (which only compares in one direction) both ways round. Arrays are
   stricter (C2y): a specified bound must match at every dimension, while an
   unspecified bound (len of -1, from `[]` or `[*]`) matches any bound, so that
   e.g. int[3][*] and int[*][2] are different associations. */
static int generic_same_type(Type *a, Type *b)
{
    /* An enum is compatible with its own tag and with its underlying type, not with another enum
       (C 6.7.2.2). The underlying type is int unless a fixed one was given (C23). */
    if ( a->enum_tag || b->enum_tag ) {
        if ( a->isconst != b->isconst || a->isvolatile != b->isvolatile )
            return 0;
        if ( a->enum_tag && b->enum_tag )
            return strcmp(a->enum_tag, b->enum_tag) == 0;
        return a->kind == b->kind && a->size == b->size && a->isunsigned == b->isunsigned
               && a->isshort == b->isshort;
    }
    if (!(a->kind == b->kind
        && a->isconst == b->isconst
        && a->isvolatile == b->isvolatile
        && a->isbool == b->isbool
        && a->isshort == b->isshort
        && (a->kind != KIND_CHAR || a->explicitly_signed == b->explicitly_signed)))
        return 0;
    if ( a->kind == KIND_ARRAY ) {
        if ( a->len != -1 && b->len != -1 && a->len != b->len )
            return 0;
        return generic_same_type(a->ptr, b->ptr);
    }
    /* short and int, char and signed char differ in the pointee as well */
    if ( (a->kind == KIND_PTR || a->kind == KIND_CPTR) && a->ptr && b->ptr
         && a->ptr->kind != KIND_FUNC && b->ptr->kind != KIND_FUNC )
        return generic_same_type(a->ptr, b->ptr);
    return type_matches(a, b) && type_matches(b, a);
}

/* True for an arithmetic operator, whose integer operands are promoted before it applies. */
static int generic_promotes(const Node *n)
{
    switch ( n->ast_type ) {
    case OP_ADD: case OP_SUB: case OP_MULT: case OP_DIV: case OP_MOD:
    case OP_AND: case OP_OR: case OP_XOR: case OP_NEG: case OP_COMP:
    case OP_USHL: case OP_SSHL: case OP_USHR: case OP_SSHR:
        return 1;
    default:
        return 0;
    }
}

/* C11 _Generic(controlling, type: expression, ..., default: expression). The controlling
   operand is parsed for its type and not evaluated. For an expression it undergoes
   lvalue conversion first: an array or a function becomes a pointer, and the top-level
   qualifiers go. C2y also lets it be a type name, which is used as written. Only the
   selected association's expression is kept; the other expressions are parsed and
   dropped. Returns what primary() returns, the selected expression's lvalue flag. */
int generic_selection(LVALUE *lval)
{
    Type   *ctype, *ccopy;
    LVALUE  chosen = {0}, dflt = {0};
    int     have_chosen = 0, have_default = 0, k_chosen = 0, k_default = 0;

    needchar('(');
    if ( (ctype = parse_expr_type()) == NULL ) {
        LVALUE operand = {0};

        int is_lvalue = heir1(&operand);

        ctype = operand.ltype;
        /* C 6.3.1.1: the operands of arithmetic are promoted, so the result of c + c is an int.
           An lvalue's node is its address (`s[0]` is an OP_ADD), not an arithmetic result. */
        if ( ctype && !is_lvalue && operand.node && generic_promotes(operand.node) && kind_is_integer(ctype->kind)
             && (ctype->kind == KIND_CHAR || ctype->isbool || ctype->isshort) )
            ctype = ctype->isunsigned && ctype->kind != KIND_CHAR && !ctype->isbool ? type_uint : type_int;
        if ( ctype == NULL ) {
            errorfmt("_Generic needs a controlling expression", 1);
            ctype = type_int;
        }
        ccopy = CALLOC(1, sizeof(*ccopy));
        if ( ctype->kind == KIND_ARRAY )
            *ccopy = *make_pointer(ctype->ptr);
        else if ( ctype->kind == KIND_FUNC )
            *ccopy = *make_pointer(ctype);
        else
            *ccopy = *ctype;
        ccopy->isconst = 0;
        ccopy->isvolatile = 0;
        ctype = ccopy;
    }
    needchar(',');
    for ( ;; ) {
        Type  *assoc = NULL;
        int    is_default = 0, k;
        LVALUE e = {0};

        if ( swallow(KW_DEFAULT) ) {
            is_default = 1;
        } else if ( (assoc = parse_expr_type()) == NULL ) {
            errorfmt("_Generic expects a type name or default", 1);
            break;
        }
        needchar(':');
        k = heir1(&e);
        if ( is_default ) {
            if ( have_default )
                errorfmt("_Generic has more than one default association", 1);
            dflt = e;
            k_default = k;
            have_default = 1;
        } else if ( !have_chosen && generic_same_type(ctype, assoc) ) {
            chosen = e;
            k_chosen = k;
            have_chosen = 1;
        }
        if ( !cmatch(',') )
            break;
    }
    needchar(')');
    if ( have_chosen ) {
        *lval = chosen;
        return k_chosen;
    }
    if ( have_default ) {
        *lval = dflt;
        return k_default;
    }
    errorfmt("No _Generic association matches the controlling type", 1);
    memset(lval, 0, sizeof(*lval));
    lval->ltype = type_int;
    lval->val_type = KIND_INT;
    lval->ptr_type = KIND_NONE;
    lval->is_const = 1;
    lval->node = ast_literal(type_int, 0);
    return 0;
}

/* C2y generic replacement (N3605): a _Generic in initialiser position selects
   its association as if that expression had been written there. The caller has
   consumed the `_Generic` name. Selection runs exactly as in generic_selection
   above (controlling operand typed, not evaluated; associations parsed and
   dropped), but instead of keeping the chosen expression's LVALUE the token
   stream is rewound to the chosen association's expression, so the caller's
   normal initialiser paths (string sizing, constant folding, the run-time
   element check) re-parse it in place. Association expressions are therefore
   parsed twice; the only duplicate side effect is a pooled string literal.
   *after_end receives the stream position just past the _Generic's closing
   parenthesis, so the caller can restore it once the chosen expression has
   been re-parsed (the chosen parse stops at the association terminator, with
   the rest of the _Generic still ahead of it in the stream). */
void generic_selection_span(int *after_end)
{
    Type   *ctype, *ccopy;
    int     chosen_start = -1, default_start = -1;
    int     have_chosen = 0, have_default = 0;

    needchar('(');
    if ( (ctype = parse_expr_type()) == NULL ) {
        LVALUE operand = {0};

        heir1(&operand);
        ctype = operand.ltype;
        if ( ctype == NULL ) {
            errorfmt("_Generic needs a controlling expression", 1);
            ctype = type_int;
        }
        ccopy = CALLOC(1, sizeof(*ccopy));
        if ( ctype->kind == KIND_ARRAY )
            *ccopy = *make_pointer(ctype->ptr);
        else if ( ctype->kind == KIND_FUNC )
            *ccopy = *make_pointer(ctype);
        else
            *ccopy = *ctype;
        ccopy->isconst = 0;
        ccopy->isvolatile = 0;
        ctype = ccopy;
    }
    needchar(',');
    for ( ;; ) {
        Type  *assoc = NULL;
        int    is_default = 0;
        LVALUE e = {0};
        int    expr_start;

        if ( swallow(KW_DEFAULT) ) {
            is_default = 1;
        } else if ( (assoc = parse_expr_type()) == NULL ) {
            errorfmt("_Generic expects a type name or default", 1);
            break;
        }
        needchar(':');
        expr_start = lptr;
        heir1(&e);
        if ( is_default ) {
            if ( have_default )
                errorfmt("_Generic has more than one default association", 1);
            default_start = expr_start;
            have_default = 1;
        } else if ( !have_chosen && generic_same_type(ctype, assoc) ) {
            chosen_start = expr_start;
            have_chosen = 1;
        }
        if ( !cmatch(',') )
            break;
    }
    needchar(')');
    *after_end = lptr;
    if ( have_chosen )
        lptr = chosen_start;
    else if ( have_default )
        lptr = default_start;
    else
        errorfmt("No _Generic association matches the controlling type", 1);
}

/* Perform a sizeof (works on variables as well */
/* The type of a parsed expression, for sizeof and typeof. A cast on an lvalue is deferred in cast_type. An
   arithmetic operator on char operands keeps char as its type here, but in C the operands are promoted first, so the
   result is an int. */
Type *expression_type(LVALUE *lv, int is_lvalue)
{
    Type *t = lv->cast_type ? lv->cast_type : lv->ltype;
    Node *n = lv->node;

    if ( !is_lvalue && lv->cast_type == NULL && t != NULL && n != NULL && t->size == 1 && kind_is_integer(t->kind) ) {
        switch ( n->ast_type ) {
        case OP_MULT: case OP_DIV: case OP_MOD: case OP_ADD: case OP_SUB:
        case OP_OR: case OP_AND: case OP_XOR:
        case OP_USHR: case OP_USHL: case OP_SSHR: case OP_SSHL:
        case OP_COMP: case OP_NEG: case AST_TERNARY:
        case OP_EQ: case OP_NE: case OP_GT: case OP_GE: case OP_LT: case OP_LE:
        case OP_OROR: case OP_ANDAND: case OP_LNEG:
            return type_int;
        default:
            break;
        }
    }
    return t;
}

/* The tag of an incomplete struct/union type, through any array layers,
   or NULL when the type is complete (or not a struct/union). */
static Type *sizeof_incomplete_tag(Type *type)
{
    while ( type && type->kind == KIND_ARRAY )
        type = type->ptr;
    if ( type && type->kind == KIND_STRUCT && type->tag && type->tag->weak )
        return type->tag;
    return NULL;
}

/* Incomplete struct/union, or an array whose bound is not known (`int[]`). */
static int sizeof_reject_incomplete(Type *type)
{
    Type *tag = sizeof_incomplete_tag(type);
    Type *t;

    if ( tag ) {
        errorfmt("sizeof of incomplete type '%s %s'", 1, tag->isstruct ? "struct" : "union", tag->name);
        return 1;
    }
    for ( t = type; t && t->kind == KIND_ARRAY; t = t->ptr ) {
        if ( t->size < 0 || t->len < 0 ) {
            errorfmt("sizeof of incomplete type", 1);
            return 1;
        }
    }
    return 0;
}

void size_of(LVALUE* lval)
{
    Type *type;
    int   brackets = 0;
    int   save_lptr = lptr;

    if ( rcmatch('(')) {
        brackets = 1;
        needchar('(');
    }
    lval->ltype = type_uint;
    lval->ptr_type = KIND_NONE;

    if ( (type = parse_expr_type()) != NULL && (!brackets || rcmatch(')')) ) {
        if ( sizeof_reject_incomplete(type) )
            lval->const_val = 0;
        else
            lval->const_val = type->size;
    } else if (tk_peek_kind_at_lptr() == TK_STRING) { /* sizeof("…") */
        StrLit str;

        read_string(&str);
        lval->const_val = str.len + str.esize;      /* the NUL as well */
    } else {
        /* An expression: parsed for its type and not evaluated, as typeof does. */
        LVALUE lv = {0};

        if ( brackets ) {
            /* Not a type name after all: the '(' begins a parenthesised
               unary expression, e.g. the cast in
               sizeof((struct done *)0)->a. Rewind and parse it as one,
               so postfix operators after the closing paren apply to the
               whole operand instead of to the sizeof result. */
            lptr = save_lptr;
            brackets = 0;
        }
        unevaluated++;
        int is_lvalue = heira(&lv);
        unevaluated--;
        Type *of = expression_type(&lv, is_lvalue);

        if ( of == NULL ) {
            errorfmt("sizeof needs a type or an expression", 1);
            lval->const_val = 2;
        } else if ( sizeof_reject_incomplete(of) ) {
            lval->const_val = 2;
        } else {
            lval->const_val = of->kind == KIND_FUNC ? 2 : of->size;
        }
    }
    if ( brackets )
        needchar(')');
    lval->is_const = 1;
    lval->val_type = KIND_INT;
    lval->ptr_type = KIND_NONE;
    lval->ltype = type_uint;
    lval->node = ast_literal(lval->ltype, lval->const_val);
    /* The sizeof value is emitted from the AST_LITERAL node. */
}

/* C2y _Countof: the number of elements of an array, as a constant. The operand is a
   type name (`_Countof(int[4])`) or an object, optionally indexed with constants and
   followed by member accesses (`_Countof(m[0])`, `_Countof(s.a)`). There are no
   variable-length arrays, so the count is always a constant. */
void count_of(LVALUE* lval)
{
    char sname[NAMESIZE];
    Type *type = NULL;
    SYMBOL *ptr;
    int brackets = 0;

    ext_check("countof", "c2y", "_Countof");
    if ( rcmatch('(')) {
        brackets = 1;
        needchar('(');
    }
    if ( (type = parse_expr_type()) == NULL && symname(sname) ) {
        if ((ptr = find_visible(sname)) != NULL) {
            type = ptr->ctype;
            for ( ;; ) {
                if ( rcmatch('[') && type && (type->kind == KIND_ARRAY || ispointer(type)) ) {
                    double val;
                    Kind valtype;
                    needchar('[');
                    constexpr(&val, &valtype, 1);
                    needchar(']');
                    type = type->ptr;
                } else if ( type && (rcmatch('.') || rmatch2("->"))
                            && (type->kind == KIND_STRUCT || (ispointer(type) && type->ptr && type->ptr->kind == KIND_STRUCT)) ) {
                    Type *mptr = get_member(type->kind == KIND_STRUCT ? type->tag : type->ptr->tag);

                    if ( mptr == NULL ) {
                        type = NULL;
                        break;
                    }
                    type = mptr;
                } else {
                    break;
                }
            }
        } else {
            errorfmt("Unknown symbol: %s", 1, sname);
        }
    }
    if ( brackets )
        needchar(')');
    if ( type == NULL || type->kind != KIND_ARRAY ) {
        errorfmt("_Countof needs an array", 1);
        lval->const_val = 0;
    } else {
        lval->const_val = type->len;
    }
    lval->is_const = 1;
    lval->val_type = KIND_INT;
    lval->ptr_type = KIND_NONE;
    lval->ltype = type_uint;
    lval->node = ast_literal(lval->ltype, lval->const_val);
}

static Type *get_member(Type *tag)
{
    char sname[NAMESIZE];
    Type *member;;

    if (cmatch('.') == NO && match("->") == NO)
        return NULL;

    if (symname(sname) && (member = find_tag_field(tag, sname))) {
        return member;
    }
    errorfmt("Unknown member: %s", 1, sname);
    return NULL;
}




/* Exponent limits of the selected format, expressed the way
   decompose_float() works: value = mantissa * 2^exp, mantissa in [0.5,1),
   which is exactly frexp()'s convention.

   *has_specials says whether the format reserves encodings for Inf/NaN.
   Only the two IEEE layouts do; MBF, z88, AM9511 and the 48-bit z80 format
   are plain sign/exponent/mantissa with every exponent value meaning a
   finite number, so a special has nowhere to go. */
static void fp_format_limits(enum maths_mode mode, int *min_exp, int *max_exp,
                             int *has_specials)
{
    switch ( mode ) {
    case MATHS_IEEE:                       /* 8-bit exp, bias 126, 255 reserved */
        *min_exp = -125; *max_exp = 128; *has_specials = 1; break;
    case MATHS_IEEE16:                     /* 5-bit exp, bias 14, 31 reserved */
        *min_exp = -13;  *max_exp = 16;  *has_specials = 1; break;
    case MATHS_Z88:                        /* 8-bit exp, bias 127, 0 means zero */
        *min_exp = -126; *max_exp = 128; *has_specials = 0; break;
    case MATHS_AM9511:                     /* 7-bit two's-complement exp, bias 0 */
        *min_exp = -64;  *max_exp = 63;  *has_specials = 0; break;
    default:                               /* MBF32/40/64 and z80: bias 128 */
        /* 3.0e38 has frexp exp 128, so it errors here (~1.7e38 max).
           sccz80 accepts and wraps. IEEE max_exp 128 accepts 3.0e38
           and saturates a larger value to Inf. Do not loosen this. */
        *min_exp = -127; *max_exp = 127; *has_specials = 0; break;
    }
}

void dofloat(enum maths_mode mode,double raw, unsigned char fa[])
{
    int min_exp, max_exp, has_specials;

    fp_format_limits(mode, &min_exp, &max_exp, &has_specials);

    /* Range-check before decomposing. decompose_float() derives the exponent
       from log(x)/log(2) and stores it in a uint8_t, so an Inf gives (int)inf
       and a NaN gives (int)NaN (both undefined), while a merely oversized
       finite value wraps the exponent field. */
    if ( isnan(raw) || isinf(raw) ) {
        if ( !has_specials ) {
            errorfmt("%s cannot be represented in the selected floating point format",
                     0, isnan(raw) ? "Not-a-number" : "Infinity");
            raw = 0.0;
        }
        /* IEEE formats: the encoders below emit the reserved pattern. */
    } else if ( raw != 0.0 ) {
        int e;

        frexp(fabs(raw), &e);
        if ( e > max_exp ) {
            if ( has_specials ) {
                raw = raw < 0 ? -INFINITY : INFINITY;   /* IEEE overflow */
            } else {
                errorfmt("Floating point constant overflows the selected floating point format",
                         0);
                raw = 0.0;
            }
        } else if ( e == min_exp - 1 ) {
            /* One exponent below the minimum is a ROUNDING case, not an
               underflow: with the mantissa in [0.5,1) such a value is at least
               half the smallest representable, so round-to-nearest takes it UP
               to that value rather than to zero. Flushing it instead breaks the
               formats' own "smallest positive" macros -- TINY_POS_AM9511 is
               written 2.7e-20 for a true minimum of 2^-65 = 2.7105e-20, and
               zeroing it turned the math suite's epsilon into 0, so every
               approximate comparison failed. No diagnostic: the value is
               representable to within one rounding step. */
            raw = raw < 0 ? -ldexp(0.5, min_exp) : ldexp(0.5, min_exp);
        } else if ( e < min_exp ) {
            warningfmt("fp-range",
                       "Floating point constant underflows the selected floating point format; using zero");
            raw = 0.0;
        }
    }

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
        fa[0] = 0x00;
        fa[1] = 0x00;
        fa[2] = 0xc0;
        fa[3] = 0x7f;
    } else if ( isinf(raw) && raw > 0 ) {
        // positive infinity: 7F800000
        pack32bit_float(0x7f800000, fa);
        fa[0] = 0x00;
        fa[1] = 0x00;
        fa[2] = 0x80;
        fa[3] = 0x7f;
    } else if ( isinf(raw) && raw < 0 ) {
        // negative infinity: FF800000
        pack32bit_float(0xff800000, fa);
    } else {
        struct fp_decomposed fs = {0};
        uint32_t fp_value = 0;

        decompose_float(raw, &fs);
        fp_value = ( ( (uint32_t)fs.mantissa[4]) | ( ((uint32_t)fs.mantissa[5]) << 8) | (((uint32_t)fs.mantissa[6]) << 16))  & 0x007fffff;
        fp_value |= (((uint32_t)fs.exponent) << 23);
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
        fp_value = ((((uint32_t)fs.mantissa[6]) << 3) |  ((((uint32_t)fs.mantissa[5]) >> 5 ) & 0x07) ) & 0x3ff  ;
        fp_value |= (((uint32_t)fs.exponent) << 10) & 0x7fc0;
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
    fp_value = ( ( (uint32_t)fs.mantissa[4]) | ( ((uint32_t)fs.mantissa[5]) << 8) | (((uint32_t)fs.mantissa[6]) << 16))  & 0x007fffff;
    fp_value |= (((uint32_t)fs.exponent) << 24);
    fp_value |= fs.sign ? 0x00800000 : 0x00000000;
    pack32bit_float(fp_value, fa);
}

static void dofloat_am9511(double raw, unsigned char fa[])
{
    struct fp_decomposed fs = {0};
    uint32_t fp_value = 0;

    if ( raw != 0.0 ) {
        decompose_float(raw, &fs);
        fp_value = (((uint32_t)fs.mantissa[4]) | ( ((uint32_t)fs.mantissa[5]) << 8) | (((uint32_t)fs.mantissa[6]) << 16)) | 0x00800000;
        fp_value |= ((((uint32_t)fs.exponent) << 24) & 0x7f000000);
        fp_value |= fs.sign ? 0x80000000 : 0x00000000;
    }
    pack32bit_float(fp_value, fa);
}


static void dofloat_mbf64(double raw, unsigned char fa[])
{
    struct fp_decomposed fs = {0};

    decompose_float(raw, &fs);

    memcpy(fa, fs.mantissa, 7);
    fa[6] |= fs.sign ? 0x80 : 00;
    fa[7] = fs.exponent;
}


static void dofloat_mbf40(double raw, unsigned char fa[])
{
    struct fp_decomposed fs = {0};

    decompose_float(raw, &fs);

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

    fs->exponent = (int)exp + exp_bias;
    for (i = 0; i < (mant_bytes * 2) + 1; i++) {
        double mult = norm * 16.;
        double res = floor(mult);
        unsigned char bit = res;

        if (i == 0 && raw > 0)
            bit -= 8;
        if (i == mant_bytes * 2) {
            if (bit > 7) {
                /* Round up: the dropped fraction is at least half an ulp
                   (the guard nibble is >= 8). Add one ulp to the stored
                   nibbles, least significant first. A positive value's top
                   stored nibble tops out at 7 (its true digit minus 8); a
                   carry into it crossing 7 is a binade crossing — the
                   mantissa wraps to zero and the exponent steps up instead
                   of landing on the invalid digit 8. A negative value's
                   top nibble may be 8..15; only a carry past every nibble
                   renormalises. (sccz80's exact hex packer does the same:
                   a carry out of an all-ones fraction increments the
                   exponent.) */
                int k;
                int carry = 1;

                for (k = mant_bytes * 2 - 1; k >= 0 && carry; k--) {
                    int byteidx = (MAX_MANTISSA_SIZE - 1) - k / 2;
                    int high = (k % 2 == 0);
                    int nib = high ? fs->mantissa[byteidx] >> 4 : fs->mantissa[byteidx] & 0x0f;
                    int limit = (k == 0 && raw > 0) ? 7 : 15;

                    if (nib == limit) {
                        nib = 0;
                        if (k == 0)
                            fs->exponent++;
                    } else {
                        nib++;
                        carry = 0;
                    }
                    if (high)
                        fs->mantissa[byteidx] = (unsigned char)((nib << 4) | (fs->mantissa[byteidx] & 0x0f));
                    else
                        fs->mantissa[byteidx] = (unsigned char)((fs->mantissa[byteidx] & 0xf0) | nib);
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


elem_t *get_elem_for_fa(unsigned char fa[], double value) 
{
    elem_t  *elem;
    const char *section = intern_section(c_rodata_section);

    LL_FOREACH(bigconst_queue, elem ) {
        if ( elem->kind == KIND_DOUBLE && elem->section == section && memcmp(elem->fa, fa, MAX_MANTISSA_SIZE) == 0 ) {
            return elem;
        }
    }
    elem = MALLOC(sizeof(*elem));
    elem->kind = KIND_DOUBLE;
    elem->litlab = getlabel();
    elem->section = section;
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


elem_t *get_elem_for_llong(char buf[8]) 
{
    elem_t  *elem;
    const char *section = intern_section(c_rodata_section);

    LL_FOREACH(bigconst_queue, elem ) {
        if ( elem->kind == KIND_LONGLONG && elem->section == section && memcmp(elem->fa, buf, 8) == 0 ) {
            return elem;
        }
    }
    elem = MALLOC(sizeof(*elem));
    elem->kind = KIND_LONGLONG;
    elem->litlab = getlabel();
    elem->section = section;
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
            gen_switch_section(elem->section);
            prefix();
            queuelabel(elem->litlab);
            col();
            nl();
            if ( elem->kind == KIND_DOUBLE) {
                char   buf[128];
                int    i, offs;

                for ( i = 0, offs = 0; i < c_fp_size; i++) {
                    offs += snprintf(buf + offs, sizeof(buf) - offs,"%s0x%02x", i != 0 ? "," : "", elem->fa[i]);
                }
                outfmt("\t;%Lf\n",elem->value);
                outfmt("\tdefb\t%s\n", buf);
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

/* IR literal-pool helpers. Reserve a big-constant slot for a wide value,
   mark it written (the IR fwrites its asm directly, bypassing outstr's
   `ld hl,i_N` auto-marking), and return the litlab. The IR emits the
   `ld hl,i_<lab>` + wide-load itself (IR_MEM_POOL). */
static int ir_pool_litlab_llong_bits(uint64_t v)
{
    uint64_t l;
    char     buf[8];
    elem_t  *elem;

    l = v & 0xffffffff;
    buf[0] = (l % 65536) % 256; buf[1] = (l % 65536) / 256;
    buf[2] = (l / 65536) % 256; buf[3] = (l / 65536) / 256;
    l = (v >> 32) & 0xffffffff;
    buf[4] = (l % 65536) % 256; buf[5] = (l % 65536) / 256;
    buf[6] = (l / 65536) % 256; buf[7] = (l / 65536) / 256;
    elem = get_elem_for_llong(buf);
    indicate_constant_written(elem->litlab);
    return elem->litlab;
}

int ir_pool_litlab_llong(zdouble dval)
{
    uint64_t v = dval < 0 ? (uint64_t)(int64_t)dval : (uint64_t)dval;
    return ir_pool_litlab_llong_bits(v);
}

int ir_pool_litlab_llong_exact(uint64_t value)
{
    return ir_pool_litlab_llong_bits(value);
}

int ir_pool_litlab_double(zdouble value)
{
    unsigned char  fa[MAX_MANTISSA_SIZE+1] = {0};
    elem_t        *elem;

    dofloat(c_maths_mode, value, fa);
    elem = get_elem_for_fa(fa, value);
    indicate_constant_written(elem->litlab);
    return elem->litlab;
}
