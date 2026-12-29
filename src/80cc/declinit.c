/*
 * Handle initialisation
 */

#include "ccdefs.h"

/* Set while parsing the initialiser of an automatic object, whose elements
   may be run-time expressions (C99) */
int init_nonconst;
int unevaluated;   /* inside sizeof/typeof: no code is wanted from the operand */

/* Allocate *list on first use */
static void ensure_list(array **list)
{
    if (*list == NULL) *list = array_init(NULL);
}

/* What stands round a string literal in a static initialiser: casts, a `&`, and plain parentheses, as in
   `(unsigned char *)"text"`, `(char *)u8"text"`, `((const char *)"text")` and `&"text"[1]`. The casts and the `&` are
   skipped, the parentheses counted so they can be closed after the literal. Anything else is left exactly where it
   was, and the counts are zero. */
static int str_parens;
static int str_addr;

static void skip_cast_before_string(void)
{
    int save = lptr;
    Type *ctype;

    str_parens = 0;
    str_addr = 0;
    for ( ;; ) {
        if ( cmatch('&') ) {
            str_addr = 1;
        } else if ( rcmatch('(') ) {
            lptr++;
            if ( tk_peek_kind_at_lptr() == TK_EOF )
                break;
            if ( (ctype = parse_expr_type()) != NULL ) {
                needchar(')');          /* a cast */
                diagnose_incomplete_array_cast(ctype);
            }
            else
                str_parens++;           /* a parenthesis round the literal */
        } else {
            break;
        }
    }
    if ( tk_peek_kind_at_lptr() != TK_STRING ) {    /* a u8 literal is a string token as well */
        lptr = save;
        str_parens = 0;
        str_addr = 0;
    }
}

/* After the literal: `+ n`, `- n` or, with a `&` in front, `[n]` move the address within the string, then the
   parentheses opened before it are closed. Returns the offset to add to the literal's place in the string pool. */
static int string_suffix(void)
{
    int    delta = 0;
    double v;
    Kind   vt;

    if ( str_addr && cmatch('[') ) {
        if ( constexpr(&v, &vt, 1) )
            delta = (int)v;
        needchar(']');
    } else if ( cmatch('+') ) {
        if ( constexpr(&v, &vt, 1) )
            delta = (int)v;
    } else if ( cmatch('-') ) {
        if ( constexpr(&v, &vt, 1) )
            delta = -(int)v;
    }
    while ( str_parens > 0 ) {
        needchar(')');
        str_parens--;
    }
    return delta;
}

/* Emit "defb" with the low n (3 or 4) bytes of val, least significant first */
static void defbytes(uint32_t val, int n)
{
    defbyte();
    for (int i = 0; i < n; i++) {
        if (i) outbyte(',');
        outdec((val >> (8 * i)) & 0xff);
    }
}

static int init(Type *type, int dump, Node **out_node);
static int agg_init(Type *type, int isflexible, array **out_list);
static int agg_init2(Type *type, int isflexible, array **out_list, int implied);


/*
 * initialise global object
 *
 * If `out_init` is non-NULL, also build an AST representation of the
 * initializer alongside the data-section emit and return it via *out_init:
 *   - scalar init        → AST_LITERAL (or whatever init() built)
 *   - aggregate / struct → AST_INIT_LIST whose `stmts` are the elements
 *   - string init        → AST_INIT_LIST of char literals (current set)
 * If `out_init` is NULL, no AST is built (matches legacy behaviour for
 * callers that don't yet need it, e.g. file-scope globals).
 */
/* The data of a static compound literal is written after the initialiser that holds it, not in the middle of
   it. While an initials() is running its text is kept here; the outermost one writes it when it is done. */
static int    initials_depth;
static char  *deferred_data;
static size_t deferred_len;

static void write_static_data(const char *text, size_t len)
{
    const char *saved = get_current_section();

    outbytes(text, len);
    if ( saved[0] ) {
        outfmt("\tSECTION\t%s\n", saved);   /* the captured text ended in another section */
    }
}

void emit_static_data(char *text, size_t len)
{
    if ( initials_depth == 0 ) {
        write_static_data(text, len);
        free(text);
        return;
    }
    deferred_data = realloc(deferred_data, deferred_len + len);
    memcpy(deferred_data + deferred_len, text, len);
    deferred_len += len;
    free(text);
}

int initials(const char *dropname, Type *type, Node **out_init)
{
    int desize = 0;
    Node *node_local = NULL;
    Node **want = out_init ? &node_local : NULL;
    initials_depth++;
    gltptr = 0;
    glblab = getlabel();

    if ( type->isconst ||
        ( (ispointer(type) || type->kind == KIND_ARRAY) &&
		(type->ptr->isconst || ((ispointer(type->ptr) || type->ptr->kind == KIND_ARRAY) && type->ptr->ptr->isconst) ) ) ) {
        gen_switch_section(get_section_name(type->namespace,c_rodata_section));
    } else {
        gen_switch_section(get_section_name(type->namespace,c_data_section));
    }
    prefix();
    outname(dropname, YES);
    col();
    nl();

    /* `= (type){ ... }`: initialising from a compound literal of the same
       type is just the brace list */
    int closeparens = 0;        /* parentheses round the compound literal */

    if (rcmatch('(') && (type->kind == KIND_STRUCT || type->kind == KIND_ARRAY)) {
        int    klptr = lptr;
        Type  *ctype;

        lptr++;
        while ( tk_peek_kind_at_lptr() == TK_LPAREN ) {
            lptr++;
            closeparens++;
        }
        if ( tk_peek_kind_at_lptr() != TK_EOF && (ctype = parse_expr_type()) != NULL
             && cmatch(')') && rcmatch('{') ) {
            /* the list follows */
        } else {
            lptr = klptr;
            closeparens = 0;
        }
    }

    if ( rcmatch('{') && type->kind != KIND_STRUCT && type->kind != KIND_ARRAY ) {
        /* A scalar takes one value in braces (C99), and since C23 (N2900) none: `int n = {5};`, `int n = {};`.
           The empty list is zero of the type. A pointer is a scalar, including
           a pointer to a struct: the brace is one expression, not a struct
           image. (Lifted from sccz80's braced-scalar fix; routing a
           ptr-to-struct here crashed on the pointee type's null fields.) */
        needchar('{');
        if ( rcmatch('}') ) {
            desize = dumpzero(1, type->size > 0 ? type->size : 1);
            if ( want ) node_local = ast_literal(type_int, 0);
        } else {
            desize = init(type, 1, want);
            cmatch(',');
        }
        needchar('}');
    } else if (cmatch('{')) {
        array *items = NULL;
        array **iout = want ? &items : NULL;
        if ( type->kind == KIND_STRUCT ) {
            desize = str_init(type->tag, iout);
        } else {
            // Aggregate initialiser
            desize = agg_init(type, 0, iout);
        }
        needchar('}');
        while ( closeparens-- > 0 )
            needchar(')');
        if (want) {
            node_local = ast_init_list(items);
        }
    } else {
        // Initialise a single one
        desize = init(type, 1, want);
    }
    gen_switch_section(currfn && currfn->flags & NONBANKED ? c_home_section : c_code_section);
    if (out_init) *out_init = node_local;
    if ( --initials_depth == 0 && deferred_len ) {
        char  *text = deferred_data;
        size_t len = deferred_len;

        deferred_data = NULL;
        deferred_len = 0;
        write_static_data(text, len);
        free(text);
    }
    return (desize);
}

static int add_bitfield(Type *bitfield, int *value, Node **node)
{
    Kind valtype;
    double cvalue;

    // Early return if we have a designated initialiser
    if ( rcmatch('.') ) return 0;

    if (constexpr(&cvalue, &valtype, 0)) {
        int ival = ((int)cvalue & (( 1 << bitfield->bit_size) - 1)) << bitfield->bit_offset;
        check_assign_range(bitfield, cvalue);
        *value |= ival;
        if (node)
            *node = ast_literal(type_int, (zdouble)(int)cvalue);
    } else {
        errorfmt("Expected a constant value for bitfield assignment", 1);
    }
    return 1;
}

/* Bits already stored in the open unit. A later designator that writes any
   of those bits would OR into the unit; reject that instead of merging.
   Positional fields and forward fields with disjoint bit ranges do not hit.
   (Lifted from sccz80, which diagnosed overlapping union bitfield
   designators instead of crashing on the null field past the end.) */
static void claim_bitfield(Type *bitfield, int *used)
{
    int mask = ((1 << bitfield->bit_size) - 1) << bitfield->bit_offset;

    if (*used & mask)
        errorfmt("Overlapping bitfield designators are not supported", 1);
    *used |= mask;
}


/*
 * Dump a run of bitfields: it starts at byte run_offset and its last bit
 * is end_bit - 1 (unnamed fields included). Pad up to next_offset, if
 * there is one: trailing unnamed bits end a run before the next member.
 * Returns the number of bytes dumped.
 */
static int dump_bitfield_run(int run_offset, int end_bit, int value, int next_offset)
{
    int bytes = ((end_bit - 1) / 8) + 1;

    outfmt("\t%s\t0x%x\n", bytes == 1 ? "defb" : "defw", value);
    if ( next_offset > run_offset + bytes ) {
        defstorage(); outdec(next_offset - run_offset - bytes); nl();
    }
    return bytes;
}

/* One parsed element of an aggregate initialiser: which field / array slot it
   fills, where its data sits in the captured output, and its AST. Designated
   initialisers may name elements out of order, so the data is captured and
   emitted in offset order afterwards. */
typedef struct {
    int     idx;
    size_t  start, end;
    Node   *node;
    int     chain;   /* .a.b or [i].f: only part of this element */
} ElemRec;

typedef struct {
    ElemRec *r;
    int      n, cap;
} ElemRecs;

static void recs_add(ElemRecs *rs, int idx, size_t start, size_t end, Node *node, int chain)
{
    int i;

    /* A chain records only part of the element. A second record for that
       element would replace the part already stored. Reject it. A full
       element may still override another full element. */
    for (i = 0; i < rs->n; i++) {
        if (rs->r[i].idx == idx && (rs->r[i].chain || chain))
            errorfmt("Partial designated initialisers for the same member are not supported", 1);
    }
    if (rs->n == rs->cap) {
        rs->cap = rs->cap ? rs->cap * 2 : 8;
        rs->r = realloc(rs->r, rs->cap * sizeof(ElemRec));
    }
    rs->r[rs->n].idx = idx;
    rs->r[rs->n].start = start;
    rs->r[rs->n].end = end;
    rs->r[rs->n].node = node;
    rs->r[rs->n].chain = chain;
    rs->n++;
}

/* The last record naming slot `idx`: a later designator overrides an earlier one */
static ElemRec *recs_find(ElemRecs *rs, int idx)
{
    for (int i = rs->n - 1; i >= 0; i--)
        if (rs->r[i].idx == idx) return &rs->r[i];
    return NULL;
}

/* AST for an element a designated initialiser did not mention: zero */
static Node *init_placeholder(Type *t)
{
    if (t->kind == KIND_STRUCT || t->kind == KIND_ARRAY)
        return ast_init_list(NULL);
    return ast_literal(t, 0);
}

static void emit_zero_bytes(int n)
{
    if (n > 0) {
        defstorage(); outdec(n); nl();
    }
}

/* The AST node an element just added to *list, if it added exactly one */
static Node *last_added(array **list, size_t before)
{
    if (list && *list && array_len(*list) == before + 1)
        return array_get_byindex(*list, before);
    return NULL;
}

/*
 * initialise structure (also called by init())
 *
 * Pads out to the size of the structure.
 * If `out_list` is non-NULL, *out_list (allocated as needed) is populated
 * with one AST node per field in source order. Bit-field-packed fields
 * collapse to a single AST_LITERAL of the assembled word value.
 */
static int str_init2(Type *tag, array **out_list, int implied);

/* Brace elision: a nested struct, union or array that has no braces of its own takes
   its elements from the enclosing list (implied == 2). It stops when it is full, and
   at a `}` or a designator, which belong to the enclosing list. If it already ate the
   comma in front of those, the enclosing list must not ask for it again. */
static int comma_eaten;

/* A designator is '.' then a member name. Blanks may sit between the dot
   and the name, and the name may start with '_', as symname() accepts. */
static int see_designator(void)
{
    int p;

    if (!rcmatch('.'))
        return 0;
    p = lptr + 1;
    while (line[p] == ' ' || line[p] == '\t' || line[p] == '\r' || line[p] == '\n')
        p++;
    return alpha(line[p]) || line[p] == 0;      /* the name can be on the next line */
}

/* The separator in front of the next element. Returns 0 if an elided list ends here. */
static int elided_comma(int elide)
{
    if ( comma_eaten ) {
        comma_eaten = 0;
        return 1;
    }
    needchar(',');
    if ( elide && ( rcmatch('}') || rcmatch('[') || see_designator() ) ) {
        comma_eaten = 1;
        return 0;
    }
    return 1;
}

/* An array of characters, or of wide ones, whose initialiser is a string literal */
static int string_for_array(Type *type)
{
    Token *tok;
    int    i = 0, esize;

    if ( type->kind != KIND_ARRAY || type->ptr == NULL || !kind_is_integer(type->ptr->kind) )
        return 0;
    (void)tk_peek_kind_at_lptr();
    while ( (tok = tk_peek(current_tokeniser, i)) && tok->kind == TK_LPAREN )
        i++;
    if ( tok == NULL )
        return 0;
    if ( tok->kind == TK_IDENT && tok->text && strcmp(tok->text, "_Generic") == 0 )
        return type->ptr->kind == KIND_CHAR;
    esize = tok->str_wide ? tok->str_wide : 1;
    return tok->kind == TK_STRING && type->ptr->size == esize;
}

/* `0 }`: a lone zero for a whole struct */
static int zero_ends_list(void)
{
    Token *tok, *next;

    if ( tk_peek_kind_at_lptr() != TK_NUMBER )
        return 0;
    tok = tk_peek(current_tokeniser, 0);
    next = tk_peek(current_tokeniser, 1);
    return tok->num.value == 0 && next && next->kind == TK_RBRACE;
}

int str_init(Type *tag, array **out_list)
{
    return str_init2(tag, out_list, 0);
}

/* `, .name`: a union's first member was given by position, and this one replaces it */
static int comma_designator(void)
{
    Token *dot, *name;

    if ( comma_eaten )
        return see_designator();
    if ( tk_peek_kind_at_lptr() != TK_COMMA )
        return 0;
    dot = tk_peek(current_tokeniser, 1);
    name = tk_peek(current_tokeniser, 2);
    return dot && dot->kind == TK_DOT && name && name->kind == TK_IDENT;
}

static int str_init2(Type *tag, array **out_list, int implied)
{
    int elide = implied == 2;
    int sz = 0;
    Type   *ptr;
    int     i;
    int     last_offset = -1;
    int     num_fields = tag->isstruct ? array_len(tag->fields) : 1;
    int     nfld_all = array_len(tag->fields);   /* a designator may name any member of a union */
    int     bitfield_value = 0;
    int     had_bitfield = 0;
    int     bit_used = 0;
    int     bitfield_first_idx = -1;
    int     has_bf = 0;
    int     nelem = 0;          /* elements parsed so far */
    int     prev_i = -1;
    int     designated = 0;     /* a designator was seen */
    int     reorder = 0;        /* elements arrived out of order */
    ElemRecs recs = {0};
    Node  **slot = NULL;
    OutCapture *cap;
    size_t  caplen;
    char   *capbuf;

    if ( elide ) implied = 0;
    for ( i = 0; tag->isstruct && i < num_fields; i++ ) {
        Type *f = array_get_byindex(tag->fields, i);
        if ( f && f->bit_size > 0 ) { has_bf = 1; break; }
    }
    if ( out_list && num_fields > 0 )
        slot = calloc(nfld_all > num_fields ? nfld_all : num_fields, sizeof(Node *));
    cap = outcapture_start();

    /* After a designator the list can name an earlier field again, so it may
       run on past the last field */
    for ( i = 0; i < num_fields || (designated && !implied)
                 || (!tag->isstruct && nelem && !implied && !elide && comma_designator()); i++ ) {
        int    chain = 0;           /* designator continues: .a.b = / .a[2] = */
        size_t alen_before;
        size_t rec_start;

        ptr = i < num_fields ? array_get_byindex(tag->fields,i) : NULL;

        if ( rcmatch('}')) {
            break;
        }
        if ( nelem != 0 && !elided_comma(elide) ) break;
        if ( ptr == NULL && !see_designator() ) {
            if ( !rcmatch('}') )
                errorfmt("Too many initialisers for structure", 1);
            break;
        }



        if ( ptr && ptr->offset == last_offset ) {
            had_bitfield = ptr->bit_offset + ptr->bit_size;
            Node *bfnode = NULL;
            if ( add_bitfield(ptr, &bitfield_value, out_list ? &bfnode : NULL) ) {
                claim_bitfield(ptr, &bit_used);
                if ( slot ) slot[i] = bfnode;
                nelem++;
                continue;
            }
        } else if ( ptr && had_bitfield ) {
            sz = ptr->offset;
            // We've finished a byte/word of bitfield, we should dump it
            dump_bitfield_run(last_offset, had_bitfield, bitfield_value, ptr->offset);
            had_bitfield = 0;
            bitfield_value = 0;
            bit_used = 0;
        }

        if ( see_designator() ) {
            char declname[NAMESIZE];
            int     j;
            Type   *ptr2 = NULL;


            // Start of an initialiser
            int  dot_pos;

            blanks();
            dot_pos = lptr;
            needchar('.');
            symname(declname);
            designated = 1;

            for ( j = 0; j < nfld_all; j++ ) {
                ptr2 = array_get_byindex(tag->fields, j);

                if ( strcmp(ptr2->name, declname) == 0 ) {
                    if ( j < i && has_bf ) {
                        errorfmt("Only forward referenced designated specifiers are supported for bitfields", 1);
                    } else {
                        int skip = ptr ? ptr2->offset - ptr->offset : -1;
                        // Storage space for the fields passed over (a later
                        // reorder ignores it and lays the fields out itself)
                        if ( skip > 0 && had_bitfield == 0) {
                            defstorage(); outdec(skip); nl();
                            sz += skip;
                        }
                        i = j;
                        ptr = ptr2;
                        if ( rcmatch('.') || rcmatch('[') )
                            chain = 1;
                        else
                            needchar('=');
                        break;
                    }
                } else {
                    ptr2 = NULL;
                }
            }
            if ( ptr2 == NULL ) {
                /* A member of an anonymous struct or union is named as if it were
                   a member of the enclosing one: the sub-list takes the designator */
                for ( j = 0; j < nfld_all; j++ ) {
                    Type *anon = array_get_byindex(tag->fields, j);

                    if ( anon->name[0] == 0 && anon->kind == KIND_STRUCT && anon->tag
                         && find_tag_field(anon->tag, declname) ) {
                        if ( j < i && has_bf )
                            errorfmt("Only forward referenced designated specifiers are supported for bitfields", 1);
                        else if ( ptr && ptr->offset < anon->offset && had_bitfield == 0 ) {
                            defstorage(); outdec(anon->offset - ptr->offset); nl();
                            sz += anon->offset - ptr->offset;
                        }
                        lptr = dot_pos;
                        i = j;
                        ptr = ptr2 = anon;
                        chain = 1;
                        break;
                    }
                }
            }
            if ( ptr2 == NULL ) {
                errorfmt("Unknown structure member %s", 1, declname);
            }

            if ( ptr->bit_size == 0 ) {
                if ( had_bitfield ) {
                    // We've finished a byte/word of bitfield, we should dump it
                    dump_bitfield_run(last_offset, had_bitfield, bitfield_value, ptr->offset);
                    sz = ptr->offset;
                    had_bitfield = 0;
                    bitfield_value = 0;
                    bit_used = 0;
                }
            }
        }

        if ( i <= prev_i )
            reorder = 1;
        prev_i = i;
        alen_before = (out_list && *out_list) ? array_len(*out_list) : 0;



        if ( ptr->bit_size ) {
            if ( had_bitfield && ptr->offset != last_offset ) {
                // A designated jump into another run: the open one goes out first
                dump_bitfield_run(last_offset, had_bitfield, bitfield_value, ptr->offset);
                had_bitfield = 0;
                bitfield_value = 0;
                bit_used = 0;
            }
            sz = ptr->offset;
            last_offset = ptr->offset;
            if (had_bitfield == 0) bitfield_first_idx = i;
            had_bitfield = ptr->bit_offset + ptr->bit_size;
            {
                Node *bfnode = NULL;
                if ( add_bitfield(ptr, &bitfield_value, out_list ? &bfnode : NULL) )
                    claim_bitfield(ptr, &bit_used);
                if ( slot ) slot[i] = bfnode;
            }
            nelem++;
            continue;
        }


        last_offset = ptr->offset;

        sz += ptr->size == -1 ? 0 : ptr->size;
        rec_start = outcapture_len(cap);
        if ( ptr->kind == KIND_STRUCT ) {
            array *sub = NULL;
            array **subout = out_list ? &sub : NULL;
            if ( chain ) {
                str_init2(ptr->tag, subout, 1);
            } else if ( rcmatch('{') ) {
                needchar('{');
                str_init(ptr->tag, subout);
                needchar('}');
            } else {
                str_init2(ptr->tag, subout, 2);
            }
            if (out_list) {
                ensure_list(out_list);
                array_add(*out_list, ast_init_list(sub));
            }
        } else if ( ptr->kind == KIND_ARRAY && ptr->ptr->kind != KIND_CHAR && !string_for_array(ptr) ) {
            array *sub = NULL;
            array **subout = out_list ? &sub : NULL;
            if ( chain ) {
                agg_init2(ptr, 0, subout, 1);
            } else if ( rcmatch('{') || ptr->len <= 0 ) {
                needchar('{');
                agg_init(ptr, ptr->size == -1 && i == num_fields - 1, subout);
                needchar('}');
            } else {
                agg_init2(ptr, 0, subout, 2);
            }
            if (out_list) {
                ensure_list(out_list);
                array_add(*out_list, ast_init_list(sub));
            }
        } else if ( ptr->kind == KIND_ARRAY ) {
            if ( rcmatch('{') || (ptr->len > 0 && !string_for_array(ptr)) ) {
                array *sub = NULL;
                array **subout = out_list ? &sub : NULL;
                if ( cmatch('{') ) {
                    agg_init(ptr,0, subout);
                    needchar('}');
                } else
                    agg_init2(ptr, 0, subout, 2);
                if (out_list) {
                    ensure_list(out_list);
                    array_add(*out_list, ast_init_list(sub));
                }
            } else {
                Node *elem = NULL;
                init(ptr,1, out_list ? &elem : NULL);
                if (out_list) {
                    ensure_list(out_list);
                    array_add(*out_list, elem);
                }
            }
        } else {
            Node *elem = NULL;
            init(ptr,1, out_list ? &elem : NULL);
            if (out_list) {
                ensure_list(out_list);
                array_add(*out_list, elem);
            }
        }
        recs_add(&recs, i, rec_start, outcapture_len(cap), last_added(out_list, alen_before), chain);
        if ( slot )
            slot[i] = last_added(out_list, alen_before);
        nelem++;
        if ( implied )
            break;
    }
    if ( !implied && !elide )
        cmatch(',');   /* L3c-11: swallow now takes a KW_ id; commas use cmatch */

    // And output
    if ( had_bitfield ) {
        // We've finished a struct initialisation with a bitfield
        sz += dump_bitfield_run(last_offset, had_bitfield, bitfield_value, -1);
        /* AST: collapse the bit-packed run to a single literal of the
           assembled value. The Type used is rough — int is fine for
           narrow packs, the consumer will see a `(?bf 0xVAL)` shape. */
        (void)bitfield_first_idx;
    }

    // Pad out the union
    if ( sz < tag->size) {
        defstorage();
        outdec(tag->size - sz);
        nl();
    }

    capbuf = outcapture_finish(cap, &caplen);
    if ( !tag->isstruct && recs.n > 1 && !has_bf ) {
        /* Members share offset 0. A later designator replaces the earlier
           one even when its index is higher, so the captured texts must not
           be concatenated. */
        ElemRec *r = &recs.r[recs.n - 1];
        Type    *f = array_get_byindex(tag->fields, r->idx);
        int      fsz = (f && f->size > 0) ? f->size : 0;

        outbytes(capbuf + r->start, r->end - r->start);
        emit_zero_bytes(tag->size - fsz);
    } else if ( reorder && !has_bf ) {
        /* Designators named fields out of order: lay the fields out by offset */
        int pos = 0;
        for ( int k = 0; k < num_fields; k++ ) {
            Type    *f = array_get_byindex(tag->fields, k);
            ElemRec *r = recs_find(&recs, k);
            int      fsz = f->size == -1 ? 0 : f->size;

            if ( f->offset > pos ) {
                emit_zero_bytes(f->offset - pos);
                pos = f->offset;
            }
            if ( r )
                outbytes(capbuf + r->start, r->end - r->start);
            else
                emit_zero_bytes(fsz);
            pos += fsz;
        }
        emit_zero_bytes(tag->size - pos);
    } else {
        outbytes(capbuf, caplen);
    }
    free(capbuf);

    if ( (designated || has_bf) && slot && out_list ) {
        /* The AST list is positional by field: place each value, zero the rest.
           A bitfield gets its own constant, not one for the whole packed run. */
        array *na = array_init(NULL);
        /* a union lists the members up to the one named, the rest zero */
        int    kmax = tag->isstruct ? num_fields : prev_i + 1;
        for ( int k = 0; k < kmax; k++ ) {
            ElemRec *r = recs_find(&recs, k);
            Node    *n = r ? r->node : slot[k];
            array_add(na, n ? n : init_placeholder(array_get_byindex(tag->fields, k)));
        }
        *out_list = na;
    }
    free(slot);
    free(recs.r);
    return tag->size;
}


/*
 * initialise aggregate
 *
 * If `out_list` is non-NULL, *out_list (allocated as needed) is populated
 * with one AST node per element in source order. Nested aggregates / inner
 * structs become AST_INIT_LIST nodes.
 */
static int agg_init2(Type *type, int isflexible, array **out_list, int implied);

int agg_init(Type *type, int isflexible, array **out_list)
{
    return agg_init2(type, isflexible, out_list, 0);
}

/*
 * Designators: `[3] = x`, `[1 ... 4] = x` (GNU range) and chains such as
 * `[2].f = x` or `[1][2] = x`. A chain is parsed as an element whose own
 * initialiser has no braces (`implied`) and holds exactly one designated
 * element. Data goes through an output capture, so elements named out of
 * order are laid out by index afterwards.
 */
static int agg_init2(Type *type, int isflexible, array **out_list, int implied)
{
    int elide = implied == 2;
    int done = 0;
    int cur = 0;            /* index of the next element */
    int maxcur = 0;         /* one past the highest element filled */
    int size = 0;
    int esz = type->ptr ? type->ptr->size : 0;
    int designated = 0;
    int reorder = 0;
    ElemRecs recs = {0};
    OutCapture *cap = outcapture_start();
    size_t  caplen;
    char   *capbuf;

    if ( elide ) implied = 0;
    while (1) {
        int    chain = 0;
        int    elided_elem = 0;
        int    lo, hi;               /* element range this value fills */
        size_t alen_before, rec_start;

        if ( rcmatch('}')) {
            break;
        }
        if ( type->len > 0 && cur >= type->len && !( designated && rcmatch('[') ) )
            break;

        if ( elide && rcmatch('[') )
            break;
        if ( type->kind == KIND_ARRAY && rcmatch('[') ) {
            double v;
            Kind   vt;

            needchar('[');
            if ( constexpr(&v, &vt, 1) == 0 )
                v = 0;
            lo = hi = (int)v;
            if ( tk_match_kind_at_lptr(TK_ELLIPSIS) ) {
                if ( constexpr(&v, &vt, 1) == 0 )
                    v = 0;
                hi = (int)v;
            }
            needchar(']');
            if ( lo < 0 || hi < lo || ( type->len > 0 && hi >= type->len ) ) {
                errorfmt("Array designator is out of range", 1);
                lo = hi = 0;
            }
            designated = 1;
            if ( lo < cur )
                reorder = 1;
            else if ( lo > cur ) {
                /* the elements passed over are zero */
                emit_zero_bytes((lo - cur) * esz);
                size += (lo - cur) * esz;
            }
            if ( hi > lo )
                reorder = 1;
            cur = lo;
            if ( rcmatch('.') || rcmatch('[') )
                chain = 1;
            else
                needchar('=');
        } else {
            lo = hi = cur;
        }
        alen_before = (out_list && *out_list) ? array_len(*out_list) : 0;
        rec_start = outcapture_len(cap);

        if ( type->kind == KIND_ARRAY && type->ptr->kind == KIND_STRUCT ) {
            /* array of struct */
            if ( chain ) {
                /* the designator goes on into the struct: no braces */
            } else if ( zero_ends_list() ) {
                needchar('0');
                break;
            } else if ( !rcmatch('{') && !designated ) {
                elided_elem = 1;
            } else if  ( done == 0 || designated ) {
                needchar('{');
            } else if ( cmatch('{') == 0 ) {
                break;
            }
            {
                array *sub = NULL;
                array **subout = out_list ? &sub : NULL;
                size += chain ? str_init2(type->ptr->tag, subout, 1)
                              : elided_elem ? str_init2(type->ptr->tag, subout, 2)
                              : str_init(type->ptr->tag, subout);
                if (out_list) {
                    ensure_list(out_list);
                    array_add(*out_list, ast_init_list(sub));
                }
            }
            cur++;
            if ( !chain && !elided_elem ) needchar('}');
        } else if ( type->ptr && type->ptr->kind == KIND_ARRAY) {
            if ( type->ptr->ptr->kind != KIND_CHAR && !string_for_array(type->ptr) ) {
                array *sub = NULL;
                array **subout = out_list ? &sub : NULL;
                if ( chain ) {
                    size += agg_init2(type->ptr, isflexible, subout, 1);
                } else if ( !rcmatch('{') && !designated && type->ptr->len > 0 ) {
                    size += agg_init2(type->ptr, isflexible, subout, 2);
                } else {
                    needchar('{');
                    size += agg_init(type->ptr, isflexible, subout);
                    needchar('}');
                }
                if (out_list) {
                    ensure_list(out_list);
                    array_add(*out_list, ast_init_list(sub));
                }
            } else {
               char needbrace = 0;
               if ( cmatch('{') )
                   needbrace = 1;
               if ( string_for_array(type->ptr) ) {
                   Node *elem = NULL;
                   size += init(type->ptr,1, out_list ? &elem : NULL);
                   if (out_list) {
                       ensure_list(out_list);
                       array_add(*out_list, elem);
                   }
               } else {
                   array *sub = NULL;
                   array **subout = out_list ? &sub : NULL;
                   size += agg_init2(type->ptr, isflexible, subout, needbrace || type->ptr->len <= 0 ? 0 : 2);
                   if (out_list) {
                       ensure_list(out_list);
                       array_add(*out_list, ast_init_list(sub));
                   }
               }
               if ( needbrace ) {
                   cmatch(',');
                   needchar('}');
               }
            }
            cur++;
        } else {
            char needbrace = 0;
            if ( cmatch('{') )
               needbrace = 1;
            {
                Node *elem = NULL;
                if ( string_for_array(type) ) {
                    size += init(type,1, out_list ? &elem : NULL);
                } else {
                    size += init(type->ptr,1, out_list ? &elem : NULL);
                }
                if (out_list) {
                    ensure_list(out_list);
                    array_add(*out_list, elem);
                }
            }
            if ( needbrace ) {
                cmatch(',');
                needchar('}');
            }
            cur++;
        }
        for ( int k = lo; k <= hi; k++ )
            recs_add(&recs, k, rec_start, outcapture_len(cap), last_added(out_list, alen_before), chain);
        if ( hi > lo )
            cur = hi + 1;
        if ( cur > maxcur )
            maxcur = cur;
        done++;
        if ( implied )
            break;
        if ( elide ) {
            if ( type->len > 0 && cur >= type->len )
                break;
            if ( rcmatch('}') )
                break;
            if ( !elided_comma(1) )
                break;
        } else if ( comma_eaten ) {
            comma_eaten = 0;
        } else if (cmatch(',') == 0)
            break;
        blanks();
    }
    if ( type->len != -1 ) {
        size += dumpzero(1, type->size - size);
    } else if ( !isflexible ) {
        if ( reorder )
            size = maxcur * esz;
        type->size = size;
        type->len = size / type->ptr->size;
    }

    capbuf = outcapture_finish(cap, &caplen);
    if ( reorder ) {
        /* Elements arrived out of order or as a range: emit them by index */
        int n = type->len != -1 ? type->len : maxcur;
        for ( int k = 0; k < n; k++ ) {
            ElemRec *r = recs_find(&recs, k);
            if ( r )
                outbytes(capbuf + r->start, r->end - r->start);
            else
                emit_zero_bytes(esz);
        }
    } else {
        outbytes(capbuf, caplen);
    }
    free(capbuf);

    if ( designated && out_list ) {
        /* The AST list is positional by element: place each value, zero the rest */
        int    n = type->len != -1 ? type->len : maxcur;
        array *na = array_init(NULL);
        for ( int k = 0; k < n; k++ ) {
            ElemRec *r = recs_find(&recs, k);
            Node    *nd = r ? r->node : NULL;
            array_add(na, nd ? nd : init_placeholder(type->ptr));
        }
        *out_list = na;
    }
    free(recs.r);
    return size;
}

/*
 * evaluate one initialiser
 *
 * if dump is TRUE, dump literal immediately
 * save character string in litq to dump later
 * this is used for structures and arrays of pointers to char, so that the
 * struct or array is built immediately and the char strings are dumped later
 */
/* A compound literal in a static initialiser: `int *p = (int[]){1, 2, 3};`, `&(struct S){...}`. It becomes an
   anonymous static object and the initialiser is its address. Returns NULL, consuming nothing, if this is not one. */
static SYMBOL *init_compound_literal(int gotref)
{
    int    klptr = lptr;
    Type  *ctype;

    if ( !rcmatch('(') )
        return NULL;
    lptr++;
    swallow(KW_STATIC);
    if ( tk_peek_kind_at_lptr() != TK_EOF && (ctype = parse_expr_type()) != NULL && cmatch(')') && rcmatch('{')
         && (ctype->kind == KIND_ARRAY || gotref) )
        return declare_compound_literal(ctype, 1);
    lptr = klptr;
    return NULL;
}

/* C2y generic replacement (N3605): a _Generic in initialiser position selects
   its association as if that expression had been written here. Each selection
   rewinds the token stream to the chosen association's expression for
   init_inner to re-parse (string sizing, constant folding and the run-time
   element check all then see the chosen expression in place); nested
   _Generics are spliced in turn. When init_inner stops — at the association
   terminator, with the rest of the _Generic still ahead in the stream — the
   stream is restored to just past the outermost closing parenthesis.
   Peeked with symname (not rmatch2, which has no identifier-boundary check)
   and rewound when not _Generic. A _Generic as a sub-expression (say
   `_Generic(...) + 1`) is not spliced: operators after the closing
   parenthesis belong to an outer expression init() does not parse. */
static int init_inner(Type *type, int dump, Node **out_node);

/* A target maps a bank to a far address at run time */
static void diagnose_banked_address(const SYMBOL *sym)
{
    if ( sym->ctype->kind != KIND_FUNC && (sym->ctype->flags & FARACC) )
        errorfmt("The address of '%s' is not a compile-time constant: it is __banked", 0, sym->name);
}

/* Emit the word of an address constant, and its tree for the caller. */
static void init_address(const ConstValue *cv, Type *type, int dump, Node **out_node)
{
    if ( cv->sym && type->kind == KIND_CPTR )
        diagnose_banked_address(cv->sym);
    if ( dump ) {
        defword();
        if ( cv->sym == NULL ) {
            printlabel(cv->litlab);
            outfmt("+%d", cv->off - lit_base(cv->litlab));
        } else {
            outname(cv->sym->name, dopref(cv->sym));
            outfmt(" + %d", cv->off);
        }
        nl();
        if ( type->kind == KIND_CPTR ) {
            defbyte(); outdec(0); nl();
        }
    }
    if ( out_node == NULL )
        return;
    if ( cv->sym == NULL ) {
        *out_node = ast_str_lit(cv->off);
        (*out_node)->litlab = cv->litlab;
    } else {
        *out_node = ast_uop(OP_ADDR, ast_global_var(cv->sym, cv->sym->name));
        if ( cv->off != 0 )
            *out_node = ast_binop(OP_ADD, *out_node, ast_literal(type_int, (zdouble)cv->off));
    }
    if ( type->kind != KIND_PTR )
        *out_node = ast_cast(type, *out_node);
}

/* Could an initialiser be an address constant? A name must be known, as the
   expression parser declares one that is not, and compound literals go elsewhere. */
static int address_init_ahead(void)
{
    int    save = lptr, ok = 1, amp;
    Token *tok;

    if ( (amp = cmatch('&')) )
        ok = !rcmatch('&');
    if ( ok && rcmatch('(') && compound_literal_ahead() )
        ok = 0;
    if ( ok && tk_peek_kind_at_lptr() == TK_IDENT ) {
        SYMBOL *ptr;

        tok = tk_peek(current_tokeniser, 0);
        ptr = tok->text ? find_visible(tok->text) : NULL;
        ok = ptr != NULL && ptr->storage != STKLOC && ptr->storage != TYPDEF;
    } else if ( ok ) {
        TokenKind k = tk_peek_kind_at_lptr();

        ok = k == TK_LPAREN || k == TK_STRING || (amp && k == TK_STAR);
        if ( amp && k == TK_NUMBER ) {      /* &1[a] */
            tok = tk_peek(current_tokeniser, 1);
            ok = tok && tok->kind == TK_LBRACK;
        }
    }
    lptr = save;
    return ok;
}

static int init(Type *type, int dump, Node **out_node)
{
    int after[16];
    int nsp = 0;
    int sz;

    for ( ;; ) {
        int  save = lptr;
        char gname[NAMESIZE];

        if ( !symname(gname) || strcmp(gname, "_Generic") ) {
            lptr = save;
            break;
        }
        if ( nsp >= 16 )
            errorfmt("_Generic nested too deeply in initialiser", 1);
        generic_selection_span(&after[nsp++]);
    }
    sz = init_inner(type, dump, out_node);
    if ( nsp )
        lptr = after[0];
    return sz;
}

static int init_inner(Type *type, int dump, Node **out_node)
{
    double value;
    zdouble zvalue = 0; /* full-precision mirror of `value` for the constdecl
                           path — a long long literal > 2^53 loses its low
                           bits as a plain double (see constexpr_z). */
    long double exact_value = 0;
    uint64_t ivalue = 0;
    Kind   valtype;
    int sz = 0; /* number of chars in queue */
    int esize = 1; /* and the size of one */
    int klptr, parencount;
    Type *trailing_cast = NULL;
    if (out_node) *out_node = NULL;

    /* An automatic aggregate element that reads a variable or calls a
       function (`{ a, b + 1, f() }`) is a run-time value: it goes into the AST
       list and the static template just holds zero. Anything that folds or is
       an address constant keeps the existing path. */
    if ( init_nonconst && out_node && tk_peek_kind_at_lptr() != TK_STRING && !rcmatch('}') && !rcmatch('{')
         && type->kind != KIND_ARRAY && type->kind != KIND_STRUCT ) {
        int              save = lptr;
        int              save_line = lineno;
        int              con;
        zdouble          zv;
        Type            *et;
        struct nodepair *pair = expression(&con, &zv, &et);

        if ( pair && wide_string_mismatch(type, pair->node) )
            errorfmt("Cannot initialise a pointer from a wide string", 1);

        if ( pair && pair->node && (ast_needs_runtime(pair->node) || (type->kind == KIND_CPTR && is_far_address(pair->node))) ) {
            check_pointer_initialiser(type, et, pair->node);
            *out_node = type->isbool ? ast_to_bool(pair->node) : near_to_far(type, et, pair->node);
            if ( dump && type->size > 0 ) {
                defstorage(); outdec(type->size); nl();
            }
            return type->size;
        }
        /* expression() reads the next line to see that no operator
           follows. line[] is then that next line, and the saved column
           is not a position on it. A numeric literal is stored below.
           A ternary, &&, ||, comma, or &name is kept as the node:
           reparsing would read '}' and store zero. An address literal's
           integer value is 0, so it must not take that numeric store. */
        if ( save_line != lineno ) {
            Node *folded = (pair && pair->node) ? ast_fold_constants(pair->node) : NULL;
            int   lit_ptr = folded && folded->type
                && (folded->type->kind == KIND_PTR || folded->type->kind == KIND_CPTR
                    || folded->type->kind == KIND_ARRAY);

            if ( folded && folded->ast_type == AST_LITERAL && !lit_ptr ) {
                zvalue = folded->zval;
                exact_value = folded->zval;
                value = (double)folded->zval;
                ivalue = node_int_bits(folded);
                goto constdecl;
            }
            if ( pair && pair->node ) {
                check_pointer_initialiser(type, et, pair->node);
                *out_node = type->isbool ? ast_to_bool(pair->node) : near_to_far(type, et, pair->node);
                if ( dump && type->size > 0 ) {
                    defstorage(); outdec(type->size); nl();
                }
                return type->size;
            }
            errorfmt("Cannot evaluate initialiser", 1);
        }
        lptr = save;
    }

    /* An address constant is parsed as any other expression, so casts, members and
       subscripts scale as they do in code. An address cast to a 16-bit integer is one
       too. What this does not cover is parsed below. */
    if ( !type->isfar
         && (type->kind == KIND_PTR
             || ((type->kind == KIND_INT || type->kind == KIND_SHORT) && !type->isbool
                 && tk_peek_kind_at_lptr() == TK_LPAREN))
         && address_init_ahead() ) {
        int        save = lptr, save_line = lineno;
        ConstValue cv;
        int        what = constexpr_value(&cv);

        if ( wide_string_mismatch(type, cv.tree) )
            errorfmt("Cannot initialise a pointer from a wide string", 1);
        if ( what != CONST_NONE )
            check_pointer_initialiser(type, cv.type, cv.tree);
        if ( what == CONST_ADDRESS && (type->kind == KIND_PTR || kind_is_integer(cv.kind)) ) {
            init_address(&cv, type, dump, out_node);
            return type->size;
        }
        /* The operator look-ahead may have read the next line: no going back then */
        if ( what == CONST_NUMBER && (type->kind == KIND_PTR || save_line != lineno) ) {
            zvalue = cv.val;
            exact_value = cv.exact;
            value = (double)cv.exact;
            ivalue = cv.ival;
            goto constdecl;
        }
        if ( save_line != lineno ) {
            errorfmt("Expecting a constant expression for static initialisation", 1);
            junk();
            return type->size;
        }
        lptr = save;
    }

    skip_cast_before_string();
    if ((sz = qstr(&value, &esize)) != -1) {
        sz++;
        if ( type->kind == KIND_ARRAY ) {
            /* Dump the literals where they are, padding out as appropriate */
            int orig_sz = sz;
            while ( str_parens > 0 ) {      /* char a[] = ("text"); */
                needchar(')');
                str_parens--;
            }
            unsigned char *str_bytes = NULL;
            if (!kind_is_integer(type->ptr->kind) || type->ptr->size != esize)
                errorfmt(esize == 1 ? "An array of non-character elements cannot be initialised from a string literal"
                                    : "Cannot initialise an array from a wide string", 1);
            if (type->len != -1 && sz - 1 > type->len) {
                /* Ooops, initialised to long a string! Only more characters than elements is worth saying. */
                warningfmt("overlong-initialization","Initialisation too long, truncating!");
            }
            if (type->len != -1 && sz > type->len) {
                /* sz counts the terminating NUL. As in C, the array holds the first len characters and no NUL: for an
                   exact fit (`char a[3] = "abc";`) that is all of them, and for a longer string it is the start of it. */
                sz = type->len;
                gltptr = sz * esize;
            }
            /* Capture string-init bytes for AST before dumplits clears glbq. */
            if (out_node) {
                str_bytes = malloc(gltptr);
                memcpy(str_bytes, glbq, gltptr);
            }
            dumplits(type->ptr->kind == KIND_CHAR ? 0 : type->ptr->size, NULL, gltptr, glblab, glbq);
            gltptr = 0;
            if (out_node) {
                /* AST: list of char/element literals. For zero-padding
                   beyond the source, we only emit the source chars (the
                   data section has been padded already; the AST records
                   the source-form values). */
                array *chars = array_init(NULL);
                for (int k = 0; k < sz; k++) {
                    uint32_t v = 0;

                    for (int b = esize - 1; b >= 0; b--)
                        v = v << 8 | str_bytes[k * esize + b];
                    array_add(chars, esize == 1 ? ast_literal(type_int, (zdouble)(int)v)
                                                : ast_literal(type->ptr, type->ptr->isunsigned ? (zdouble)v
                                                              : esize == 2 ? (zdouble)(int16_t)v : (zdouble)(int32_t)v));
                }
                free(str_bytes);
                *out_node = ast_init_list(chars);
            }
            (void)orig_sz;
            if ( type->len != -1 ) {
                dumpzero(type->size/ type->len, type->len - sz);
                return type->size;
            }
            type->size = sz * esize;
            type->len = sz;
            return type->size;
        } else if ( type->kind != KIND_PTR) {
            UT_string  *str;
            utstring_new(str);
            utstring_printf(str,"Can't assign char * to type: ");
            type_describe(type, str);
            errorfmt("%s", 1, utstring_body(str));
            utstring_free(str);
        } else {
            int32_t ivalue = value;
            int     label;
            /* Store the literals in the queue! */
            storeq(sz * esize, glbq, &ivalue);
            gltptr = 0;
            label = lit_label(ivalue);
            ivalue += string_suffix() * esize;      /* "text" + 1, &"text"[1] */
            defword();
            printlabel(label);
            outbyte('+');
            outdec(ivalue - lit_base(label));
            nl();
            /* AST: a string-pool reference. IR_LD_STR re-emits
               `i_<litlab>+offset` (matching the static defw above);
               ivalue is the pool offset set by storeq. The node must keep
               the label, or it lowers to a bogus immediate (e.g. char*
               field got 17, not &"Hello"). */
            if (out_node) {
                *out_node = ast_str_lit(ivalue);
                (*out_node)->litlab = label;
            }
            return 2;
        }
    } else {
        /* djm, catch label names in structures (for (*name)() initialisation */
        char sname[NAMESIZE];
        SYMBOL *ptr;
        int   gotref;

        if ( rmatch2("sizeof") || rmatch2("__builtin_offsetof") || rmatch2("_Alignof") || (c_c23 && rmatch2("alignof"))) {
            if ( constexpr(&value, &valtype, 1) ) {
                zvalue = value;   /* small; keep zvalue in sync for constdecl */
                goto constdecl;
            }
            errorfmt("Expecting a constant expression for static initialisation\n",1);
        }
        
        SYMBOL *complit = init_compound_literal(0);

        // Kill any casts
        if (!complit && rcmatch('(') ) {
            Type  *ctype;
            int klptr = lptr;
            lptr++;
            /* The tokeniser reports TK_EOF at file end and at the empty
               line state. */
            if ( tk_peek_kind_at_lptr() != TK_EOF && (ctype = parse_expr_type()) != NULL ) {
                needchar(')');
                diagnose_incomplete_array_cast(ctype);
                /* A cast in a number is part of its value: `(int)(double)1.5`, `(char)300` */
                if ( type->kind != KIND_PTR && type->kind != KIND_CPTR && !ispointer(ctype) && ctype->kind != KIND_FUNC
                     && ctype->kind != KIND_STRUCT && ctype->kind != KIND_ARRAY ) {
                    int        castend = lptr, save_line = lineno;
                    ConstValue cv;

                    lptr = klptr;
                    if ( constexpr_value(&cv) == CONST_NUMBER ) {
                        zvalue = cv.val;
                        exact_value = cv.exact;
                        value = (double)cv.exact;
                        ivalue = cv.ival;
                        goto constdecl;
                    }
                    if ( save_line != lineno ) {
                        errorfmt("Expecting a constant expression for static initialisation", 1);
                        junk();
                        return type->size;
                    }
                    lptr = castend;
                }
            } else {
                lptr = klptr;
            }
        }

        gotref = complit ? 0 : cmatch('&');
        if ( !complit )
            complit = init_compound_literal(gotref);

        // Might be a cast afterwards as well
        parencount = 0;
        klptr = lptr;
again:
        if (!complit && rcmatch('(') ) {
            Type  *ctype;
            lptr++;
            /* The tokeniser reports TK_EOF at file end and at the empty
               line state. */
            if ( tk_peek_kind_at_lptr() != TK_EOF && (ctype = parse_expr_type()) != NULL ) {
                needchar(')');
                /* constexpr rewinds over this cast and parses it again. */
                trailing_cast = ctype;
            } else {
                parencount++;
                goto again;
            }
        }


        if ( !gotref && !complit )
            gotref = cmatch('&');       /* (&g): the & is inside the parentheses */

        if (complit ? (snprintf(sname, sizeof(sname), "%s", complit->name), 1) : symname(sname) ) {
            /* `sizeof` / `__builtin_offsetof` read as plain identifiers here.
               The unparenthesised form is taken by the rmatch2() branch above;
               a parenthesised one — `(sizeof(T) + 3) & ~3` — walks the paren
               loop above and would be looked up as a global. Rewind past the
               consumed parens and fold the whole initialiser instead. */
            if (strcmp(sname, "sizeof") == 0
             || strcmp(sname, "__builtin_offsetof") == 0
             || strcmp(sname, "_Alignof") == 0
             || (c_c23 && strcmp(sname, "alignof") == 0)) {
                lptr = klptr;
                parencount = 0;
                if ( constexpr_z_exact(&zvalue, &ivalue, &valtype, 1,
                                       &exact_value) ) {
                    value = (double)exact_value;
                    goto constdecl;
                }
                errorfmt("Expecting a constant expression for static initialisation\n",1);
                junk();
            } else if ( !gotref && !ispointer(type) && type->kind != KIND_ARRAY && find_const_object(sname) ) {
                /* a named constant (constexpr, or a const integer, N3833) starts a constant expression */
                lptr = klptr;
                parencount = 0;
                constexpr_z_exact(&zvalue, &ivalue, &valtype, 1, &exact_value);
                value = (double)exact_value;
                goto constdecl;
            } else if ((ptr = find_visible(sname)) && ptr->storage != STKLOC) {
                Type *ptype = ptr->ctype;

                /* Actually found sommat..very good! */
                if ( ispointer(type)|| type->kind == KIND_ARRAY ) {
                    diagnose_incomplete_array_cast(trailing_cast);
                    int offset = 0;
                    Type *as_struct_ptype = ptype;
                    /* this is &xx.yy.zz kind of deal */
                    while (as_struct_ptype->kind == KIND_STRUCT && rcmatch('.')) {
                        cmatch('.');
                        char subname[NAMESIZE];
                        Type *member = NULL;
                        if (symname(subname) && (member = find_tag_field(as_struct_ptype->tag, subname))) {
                            offset += member->offset;
                        } else {
                            errorfmt("Tag <%s> not found in struct", 1, subname);
                        }
                        as_struct_ptype = member;
                    }

                    /* The value of an object, or an element reached through a pointer
                       object, is not known until run time. An array or a function is
                       its own address. */
                    if ( ispointer(type) && !complit && as_struct_ptype
                         && as_struct_ptype->kind != KIND_FUNC && as_struct_ptype->kind != KIND_ARRAY
                         && (!gotref || rcmatch('[') || rmatch2("->")) ) {
                        errorfmt("Initialiser element is not a compile-time constant",1);
                    }

                    if ( rcmatch('[')) {
                        if ( gotref == 0 ) {
                            errorfmt("Initialiser element is not a compile-time constant",1);
                        }
                        while ( rcmatch('[')) {
                            if ( ispointer(ptype) || ptype->kind == KIND_ARRAY) {
                                double val;
                                Kind valtype;
                                needchar('[');
                                constexpr(&val, &valtype,  1);
                                needchar(']');
                                offset += ( ptype->size / ptype->len) * val;
                                ptype = ptype->ptr;
                            } else {
                                errorfmt("Cannot subscript a non-pointer", 1);
                                break;                                
                            }
                        }
                    } else if ( cmatch('+') ) {
                        if ( constexpr(&value, &valtype, 1) ) {
                            /* `&sym + N` — N is in elements, so scale to
                               bytes by the pointee size. The `[N]` branch
                               above scales the same way. */
                            int elem = 1;
                            if (ptype->kind == KIND_ARRAY && ptype->len > 0)
                                elem = ptype->size / ptype->len;
                            else if (ispointer(ptype) && ptype->ptr)
                                elem = ptype->ptr->size;
                            offset = (int)value * elem;
                        }
                    } else if ( cmatch('-') ) {
                        if ( constexpr(&value, &valtype, 1) ) {
                            int elem = 1;
                            if (ptype->kind == KIND_ARRAY && ptype->len > 0)
                                elem = ptype->size / ptype->len;
                            else if (ispointer(ptype) && ptype->ptr)
                                elem = ptype->ptr->size;
                            offset = (int)value * elem * -1;
                        }
                    }
                    diagnose_banked_address(ptr);
                    defword();
                    outname(ptr->name, dopref(ptr));
                    outfmt(" + %d",offset);
                    nl();
                    if ( type->isfar || type->kind == KIND_CPTR ) {
                        defbyte(); outdec(0); nl();
                    }
                    /* AST: address-of-symbol initializer. Build
                       (addr <gv=ptr>) and add offset if non-zero. The
                       walker can re-emit `defw _name + offset`. */
                    if (out_node) {
                        Node *addr = ast_uop(OP_ADDR, ast_global_var(ptr, ptr->name));
                        if (offset != 0) {
                            *out_node = ast_binop(OP_ADD, addr,
                                                  ast_literal(type_int, (zdouble)offset));
                        } else {
                            *out_node = addr;
                        }
                        if (type->kind == KIND_CPTR)
                            *out_node = ast_cast(type, *out_node);
                    }
                } else if (ptr->type == KIND_ENUM) {
                    lptr = klptr;
                    constexpr(&value, &valtype, 1);
                    zvalue = value;   /* small; keep zvalue in sync for constdecl */
                    ivalue = (uint64_t)(int64_t)value;   /* the AST literal is built from ivalue */
                    goto constdecl;
                } else {
                    diagnose_incomplete_array_cast(trailing_cast);
                    errorfmt("Dodgy declaration (not pointer)", 0);
                    junk();
                }
                while ( parencount--) 
                    needchar(')');
            } else if ( c_c23 && (!strcmp(sname, "true") || !strcmp(sname, "false") || !strcmp(sname, "nullptr")) ) {
                /* C23 keyword constants as a whole initialiser */
                lptr = klptr;
                constexpr(&value, &valtype, 1);
                zvalue = value;
                ivalue = (uint64_t)(int64_t)value;   /* the AST literal is built from ivalue */
                goto constdecl;
            } else {
                diagnose_incomplete_array_cast(trailing_cast);
                errorfmt("Unknown symbol: %s", 1, sname);
                junk();
            }
        } else if (rcmatch('}')) {        
#if 0
            dumpzero(size,*dim);
#endif
            lptr = klptr;
            return 0;
        } else if ( lptr= klptr, constexpr_z_exact(&zvalue, &ivalue, &valtype,
                                                   1, &exact_value)) {
            value = (double)exact_value;
constdecl:
            if ( type->isbool ) {
                /* a bool holds 0 or 1 */
                value = value != 0;
                zvalue = value;
                ivalue = (uint64_t)value;
            }
            check_assign_range(type, value);
            /* AST: capture the constant init as a single AST_LITERAL of
               the declared type. zvalue (zdouble / long double) carries a
               64-bit long long literal unclipped on x86; `value` (double)
               would drop its low bits. (long double == double on macOS.) */
            if (out_node) {
                *out_node = (kind_is_integer(type->kind))
                          ? ast_literal_int(type, ivalue)
                          : ast_literal(type, zvalue);
            }
            if (dump) {
                /* struct member or array of pointer to char */
                if ( type->kind == KIND_DOUBLE ) {
                    unsigned char  fa[MAX_MANTISSA_SIZE + 1] = { 0 };
                    int      i;
                    /* parse the float constant and dump its bytes */
                    dofloat(c_maths_mode,(double)exact_value, fa);
                    defbyte();
                    for ( i = 0; i < c_fp_size; i++ ) {
                        if ( i ) outbyte(',');
                        outdec(fa[i]);
                    }
                } else if (type->kind == KIND_FLOAT16) {
                    unsigned char  fa[MAX_MANTISSA_SIZE + 1] = { 0 };
                    dofloat(MATHS_IEEE16, value, fa);
                    defword();
                    outdec(fa[1] << 8 | fa[0]);
                } else if (type->kind == KIND_LONGLONG ){
                    uint64_t raw = ivalue;
                    uint32_t val = (uint32_t)raw;
                    /* there appears to be a bug in z80asm regarding defq */
                    defbytes(val, 4);
                    nl();
                    val = (uint32_t)(raw >> 32);
                    defbytes(val, 4);
                } else if (type->kind == KIND_LONG ){
                    uint32_t val = (uint32_t)ivalue;
                    /* there appears to be a bug in z80asm regarding defq */
                    defbytes(val, 4);
                } else if (type->kind == KIND_CPTR) {
                    uint32_t val = (uint32_t)ivalue;
                    defbytes(val, 3);
                } else if ( type->kind == KIND_ACCUM16 ) {
                    uint16_t val = ((int16_t)((value) / (1.0 / 256.0) + ((value) >= 0 ? 0.5 : -0.5)));
                    defword();
                    outdec(val);
                } else if ( type->kind == KIND_ACCUM32) {
                    uint32_t val = ((int32_t)((value) / (1.0 / 65536.0) + ((value) >= 0 ? 0.5 : -0.5)));
                    defbytes(val, 4);
                } else {
                    if (type->kind == KIND_CHAR ) 
                        defbyte();
                    else
                        defword();
                    outdec(value);
                }
                nl();
                /* Dump out a train of zeros as appropriate */
                // if (ident == ID_ARRAY && more == 0) {
                //     dumpzero(size, (dim) - 1);
                // }

            } else {
                if ( type->kind == KIND_DOUBLE ) {
                    unsigned char  fa[6];
                    int            i;

                    /* parse the float constant and dump its bytes */
                    dofloat(c_maths_mode,value, fa);
                    for ( i = 0; i < c_fp_size; i++ ) {
                        stowlit(fa[i], 1);
                    }
                } else {
                    stowlit(value, type->size);
                }
            }
        } else {
            lptr = klptr;
            return 0; // Nothing parsed
        }
    } 
    return type->size;
}
