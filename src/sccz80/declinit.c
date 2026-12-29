/*
 * Handle initialisation
 */

#include "ccdefs.h"

static void output_double_string_load(double value);
static int init(Type *type, int dump);
static int agg_init(Type *type, int isflexible);
static int agg_init2(Type *type, int isflexible, int implied, int elide);
static int str_init2(Type *tag, int implied, int elide);
static void emit_zero_bytes(int n);

/* Defined with the run-time leaf buffer. initials() reads them. */
static int nc_auto;
static int nc_runtime;
static int nc_opaque;
static int nc_saw_bf;

/* A designator is '.' then a member name. Blanks, including a line
   break, may sit between the dot and the name. The look-ahead rewinds.
   The name may start with '_', as symname() accepts. */
static int see_designator(void)
{
    int yes = 0;

    if (!rcmatch('.'))
        return 0;
    line_spec_begin();
    lptr++;
    blanks();
    if (alpha(ch()) || ch() == '_')
        yes = 1;
    line_spec_reject();
    return yes;
}

/* L immediately followed by a quote is a wide string, not the name L. */
static int see_wide_string(void)
{
    blanks();
    return ch() == 'L' && nch() == '"';
}

/* A wide string is 16-bit integer units. short stays KIND_INT.
   A pointer, a struct or a union is also 2 bytes on Z80 and is not
   a wide unit. An enum object is KIND_INT, so it stays with int. */
static int wide_int_element(Type *elem)
{
    return elem != NULL && elem->size == 2 && elem->kind == KIND_INT;
}

/* 1 when a comma, then a designator, is next. The comma stays with the
   enclosing list. A look-ahead that reads another line is rewound; the
   same hold keeps a pipe from being closed at end of file. */
static int comma_then_designator(void)
{
    int yes = 0;

    line_spec_begin();
    if (rcmatch(',')) {
        lptr++;
        blanks();
        if (rcmatch('[') || see_designator())
            yes = 1;
    }
    line_spec_reject();
    return yes;
}

/* `{0}` and `{0,}` on a sized array of structs is the whole image, so
   the loader can zero it with one defs. A longer list stays with elision.
   The closing brace is left for the caller. */
static int take_lone_zero_closer(void)
{
    line_spec_begin();
    blanks();
    if (ch() == '0' && !an(nch()) && nch() != '.') {
        lptr++;
        blanks();
        if (ch() == ',') {
            lptr++;
            blanks();
        }
        if (ch() == '}') {
            line_spec_accept();
            return 1;
        }
    }
    line_spec_reject();
    return 0;
}


/* Data that a function declares, when it goes to the section of the function's own code: it is kept here until
   the code is complete, or it would be run. */
static t_buffer **held_data;
static int        n_held_data;

static t_buffer *hold_function_data(const char *section)
{
    if (currfn == NULL || !infunc
        || strcmp(section, currfn->flags & NONBANKED ? c_home_section : c_code_section) != 0)
        return NULL;
    held_data = REALLOC(held_data, (n_held_data + 1) * sizeof(*held_data));
    return held_data[n_held_data++] = startbuffer(1);
}

void write_held_data(void)
{
    int i;

    for (i = 0; i < n_held_data; i++)
        clearbuffer(held_data[i]);
    n_held_data = 0;
}

/*
 * initialise global object
 */
int initials(const char *dropname, Type *type)
{
    int desize = 0;
    const char *section;
    t_buffer *held;
    gltptr = 0;
    glblab = getlabel();

    // We can only use rodata_compile (i.e. ROM if double string isn't enabled)
    if ( (type->isconst && !c_double_strings) ||
        ( (ispointer(type) || type->kind == KIND_ARRAY) && 
		(type->ptr->isconst || ((ispointer(type->ptr) || type->ptr->kind == KIND_ARRAY) && type->ptr->ptr->isconst) ) ) ) {
        section = get_section_name(type->namespace,c_rodata_section);
    } else {
        section = get_section_name(type->namespace,c_data_section);
    }
    held = hold_function_data(section);
    gen_switch_section(section);
    prefix();
    outname(dropname, YES);
    nl();

    if (cmatch('{')) {
        /* C90: a scalar initialiser is one expression, optionally in braces
           (`int n = { 3 }`, `struct S *p = { &s }`). C23 (N2900): `{}` is
           zero of the type. A pointer is a scalar, including a pointer to
           a struct: the brace is not a struct image.
           A known-size automatic holds the image until the walk finishes:
           a run-time leaf replaces it with zeros. */
        int scalar_brace = type->kind != KIND_STRUCT && type->kind != KIND_ARRAY;
        t_buffer *img = NULL;

        if (nc_auto && !scalar_brace)
            img = startbuffer(1);
        if (scalar_brace && rcmatch('}')) {
            desize = dumpzero(1, type->size > 0 ? type->size : 1);
        } else if (scalar_brace) {
            desize = init(type, 1);
            cmatch(',');
        } else if ( type->kind == KIND_STRUCT || ( type->kind == KIND_PTR && type->ptr->kind == KIND_STRUCT)) {
            if ( type->kind == KIND_PTR ) {
                point();
            }
            desize = str_init(type->kind == KIND_STRUCT ? type->tag : type->ptr);
        } else {
            // Aggregate initialiser
            desize = agg_init(type, 0);
        }
        needchar('}');
        if (img) {
            if (currentbuffer == img)
                suspendbuffer();
            if (nc_runtime && (nc_opaque || nc_saw_bf))
                errorfmt("Non-constant initialiser is not supported for this aggregate", 1);
            if (nc_runtime) {
                discardbuffer(img);
                emit_zero_bytes(desize > 0 ? desize : type->size);
            } else {
                clearbuffer(img);
            }
        }
    } else {
        // Initialise a single one
        desize = init(type, 1);
    }
    if (held)
        suspendbuffer();
    gen_switch_section(currfn && currfn->flags & NONBANKED ? c_home_section : c_code_section);
    return (desize);
}

/* Write the function-name bytes. Output goes straight to the file: a
   staged expression can be thrown away, and the label must stay. */
void emit_implicit_func(SYMBOL *sym)
{
    char *saved_stage;
    t_buffer *saved_buf;
    const char *text, *section;

    if (sym == NULL || sym->implicit_func != 1 || currfn == NULL)
        return;
    sym->implicit_func = 2;
    text = currfn->name;
    saved_stage = stagenext;
    saved_buf = currentbuffer;
    stagenext = NULL;
    currentbuffer = NULL;

    section = get_section_name(sym->ctype ? sym->ctype->namespace : NULL, c_rodata_section);
    hold_function_data(section);
    gen_switch_section(section);
    prefix();
    outname(sym->name, YES);
    nl();
    defmesg();
    outstr(text);
    outbyte('"');
    nl();
    defbyte();
    outdec(0);
    nl();
    gen_switch_section(currfn->flags & NONBANKED ? c_home_section : c_code_section);

    stagenext = saved_stage;
    currentbuffer = saved_buf;
}

static int add_bitfield(Type *bitfield, int *value)
{
    Kind valtype;
    double cvalue;

    // Early return if we have a designated initialiser
    if ( rcmatch('.') ) return 0;

    if (constexpr(&cvalue, &valtype, 0)) {
        if (bitfield->isbool)
            cvalue = fold_bool_const(cvalue, NULL, 0, NULL);
        int ival = ((int)cvalue & (( 1 << bitfield->bit_size) - 1)) << bitfield->bit_offset;
        check_assign_range(bitfield, cvalue);
        *value |= ival;
    } else {
        errorfmt("Expected a constant value for bitfield assignment", 1);
    }
    return 1;
}

/* Bits already stored in the open unit. A later designator that writes any
   of those bits would OR into the unit; reject that instead of merging.
   Positional fields and forward fields with disjoint bit ranges do not hit. */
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

/* One captured initialiser. Offsets are into the t_buffer that was current
   while the element was emitted. A later full record for the same idx wins.
   `chain` is set when the record is only part of that member (.a.b, [i].f).
   A second record for the idx is an error when either one is a chain: the
   two texts cannot be merged. */
typedef struct {
    int idx;
    int start;
    int end;
    int chain;
} InitSpan;

typedef struct {
    InitSpan *r;
    int n;
    int cap;
} InitSpans;

static void spans_add(InitSpans *rs, int idx, int start, int end, int chain)
{
    int i;

    for (i = 0; i < rs->n; i++) {
        if (rs->r[i].idx == idx && (rs->r[i].chain || chain))
            errorfmt("Partial designated initialisers for the same member are not supported", 1);
    }
    if (rs->n == rs->cap) {
        rs->cap = rs->cap ? rs->cap * 2 : 8;
        rs->r = REALLOC(rs->r, (size_t)rs->cap * sizeof(InitSpan));
    }
    rs->r[rs->n].idx = idx;
    rs->r[rs->n].start = start;
    rs->r[rs->n].end = end;
    rs->r[rs->n].chain = chain;
    rs->n++;
}

static InitSpan *spans_find(InitSpans *rs, int idx)
{
    int i;

    for (i = rs->n - 1; i >= 0; i--) {
        if (rs->r[i].idx == idx)
            return &rs->r[i];
    }
    return NULL;
}

static void emit_zero_bytes(int n)
{
    if (n > 0) {
        defstorage();
        outdec(n);
        nl();
    }
}

/* Pop buf, if it is current, so the following output lands in the parent
   buffer (or the file). Nested inits replay into the caller this way. */
static void suspend_capture(t_buffer *buf)
{
    if (currentbuffer == buf)
        suspendbuffer();
}

static void replay_text(char *base, int start, int end)
{
    char saved;

    if (end <= start)
        return;
    saved = base[end];
    base[end] = 0;
    outstr(base + start);
    base[end] = saved;
}

static void replay_capture(t_buffer *buf)
{
    if (buf->next > buf->start) {
        *buf->next = 0;
        outstr(buf->start);
    }
}

/* Known-size automatic aggregate. Constant leaves stay in the data image.
   A run-time scalar leaf zeros that image and stores every leaf, in list
   order, after copy_to_stack. The store text is generated at the
   post-allocation Zsp and replayed; it is not run again.
   nc_auto, nc_runtime, nc_opaque and nc_saw_bf are declared above so
   initials() can see them. */
static SYMBOL *nc_sym;
static int nc_base;
static t_buffer *nc_stores;
static t_buffer *nc_hold;

enum { NC_NUM, NC_STR, NC_ADDR };

typedef struct {
    int how;
    int offset;
    int dup_step;
    int dup_count;
    Type *type;
    zdouble value;
    uint64_t int_value;
    int int_valid;
    int litlab;
    int litoff;
    SYMBOL *sym;
    int addroff;
} NcLeaf;

static NcLeaf *nc_pend;
static int nc_pend_n;
static int nc_pend_cap;

static int nc_scalar(Type *type)
{
    return type && type->kind != KIND_ARRAY && type->kind != KIND_STRUCT
        && type->kind != KIND_FUNC && type->kind != KIND_NONE;
}

static void nc_enter(void)
{
    nc_hold = currentbuffer;
    currentbuffer = nc_stores;
}

static void nc_leave(void)
{
    currentbuffer = nc_hold;
}

static void nc_push_addr(int offset)
{
    getloc(nc_sym, offset);
    zpush();
}

static void nc_put(Type *type)
{
    LVALUE dest = {0};

    dest.ltype = type;
    dest.symbol = nc_sym;
    if (type->isfar && type->kind != KIND_CPTR) {
        const2(0);
        dest.indirect_kind = KIND_CPTR;
        dest.val_type = KIND_CPTR;
    } else {
        dest.indirect_kind = type->kind;
        dest.val_type = type->kind;
    }
    putstk(&dest);
}

static void nc_emit_num(Type *type, int offset, zdouble value, uint64_t iv, int valid)
{
    LVALUE lval = {0};

    nc_enter();
    nc_push_addr(offset);
    lval.ltype = type;
    lval.val_type = type->kind;
    lval.const_val = value;
    lval.int_const_valid = valid;
    lval.int_const_val = iv;
    load_constant(&lval);
    nc_put(type);
    nc_leave();
}

static void nc_emit_str(Type *type, int offset, int lab, int off)
{
    nc_enter();
    nc_push_addr(offset);
    immedlit(lab, off);
    nl();
    if (type->kind == KIND_CPTR)
        gen_conv_uint2long();           /* bank 0 */
    nc_put(type);
    nc_leave();
}

static void nc_emit_addr(Type *type, int offset, SYMBOL *sym, int addroff)
{
    nc_enter();
    nc_push_addr(offset);
    immed();
    outname(sym->name, dopref(sym));
    outfmt(" + %d\n", addroff);
    if (type->kind == KIND_CPTR)
        gen_conv_uint2long();           /* bank 0 */
    nc_put(type);
    nc_leave();
}

/* Copy n bytes from one stack slot of this object to another. Both
   offsets are from the post-allocation SP. The ranges do not overlap. */
static void nc_copy_bytes(int src, int dst, int n)
{
    if (n <= 0 || src == dst)
        return;
    nc_enter();
    outfmt("\tld\thl,%d\n", src);
    ol("add\thl,sp");
    ol("ld\td,h");
    ol("ld\te,l");
    outfmt("\tld\thl,%d\n", dst);
    ol("add\thl,sp");
    ol("ex\tde,hl");
    outfmt("\tld\tbc,%d\n", n);
    ol("ldir");
    nc_leave();
}

static void nc_queue(NcLeaf leaf)
{
    int d;

    if (!nc_auto || !nc_scalar(leaf.type))
        return;
    if (leaf.dup_count < 1)
        leaf.dup_count = 1;
    if (nc_runtime) {
        for (d = 0; d < leaf.dup_count; d++) {
            int off = leaf.offset + d * leaf.dup_step;

            if (leaf.how == NC_STR)
                nc_emit_str(leaf.type, off, leaf.litlab, leaf.litoff);
            else if (leaf.how == NC_ADDR)
                nc_emit_addr(leaf.type, off, leaf.sym, leaf.addroff);
            else
                nc_emit_num(leaf.type, off, leaf.value, leaf.int_value, leaf.int_valid);
        }
        return;
    }
    if (nc_pend_n == nc_pend_cap) {
        nc_pend_cap = nc_pend_cap ? nc_pend_cap * 2 : 8;
        nc_pend = REALLOC(nc_pend, (size_t)nc_pend_cap * sizeof(NcLeaf));
    }
    nc_pend[nc_pend_n++] = leaf;
}

static void nc_flush(void)
{
    NcLeaf *saved;
    int n, i;

    if (!nc_runtime || nc_pend_n == 0)
        return;
    saved = nc_pend;
    n = nc_pend_n;
    nc_pend = NULL;
    nc_pend_n = 0;
    nc_pend_cap = 0;
    for (i = 0; i < n; i++)
        nc_queue(saved[i]);
    free(saved);
}

static void nc_pend_repeat(int mark, int step, int count)
{
    int i;

    if (mark < 0)
        mark = 0;
    for (i = mark; i < nc_pend_n; i++) {
        nc_pend[i].dup_step = step;
        nc_pend[i].dup_count = count;
    }
}

static void nc_note_num(Type *type, zdouble value, uint64_t iv, int valid)
{
    NcLeaf leaf = {0};

    leaf.how = NC_NUM;
    leaf.offset = nc_base;
    leaf.type = type;
    leaf.value = value;
    leaf.int_value = iv;
    leaf.int_valid = valid;
    nc_queue(leaf);
}

static void nc_note_str(Type *type, int lab, int off)
{
    NcLeaf leaf = {0};

    leaf.how = NC_STR;
    leaf.offset = nc_base;
    leaf.type = type;
    leaf.litlab = lab;
    leaf.litoff = off;
    nc_queue(leaf);
}

static void nc_note_addr(Type *type, SYMBOL *sym, int addroff)
{
    NcLeaf leaf = {0};

    leaf.how = NC_ADDR;
    leaf.offset = nc_base;
    leaf.type = type;
    leaf.sym = sym;
    leaf.addroff = addroff;
    nc_queue(leaf);
}

/* A scalar leaf the image encoder cannot take: a local, a global that
   is not an address constant, or an expression that is not a constant
   (a leading literal or operator, sizeof, parentheses, "s" + n).
   Rewind and parse one expression. A comma still separates leaves;
   expression() stops at it. */
static int nc_try_runtime(Type *type, int leaf_at, int dump)
{
    Kind expr;
    Type *expr_type = NULL;
    char *before, *start;
    int vconst;
    zdouble val;

    if (!nc_auto || !nc_scalar(type) || nc_sym == NULL)
        return 0;
    if (nc_saw_bf)
        errorfmt("Non-constant initialiser in a bitfield structure is not supported", 1);
    if (nc_opaque)
        errorfmt("Non-constant initialiser mixed with a string aggregate is not supported", 1);

    lptr = leaf_at;
    nc_runtime = 1;
    nc_flush();

    nc_enter();
    nc_push_addr(nc_base);
    setstage(&before, &start);
    expr = expression(&vconst, &val, &expr_type);
    if (expr_type == NULL)
        expr_type = type;
    if (expr_type->kind == KIND_VOID)
        warningfmt("void","Assigning from a void expression");
    check_pointer_namespace(type, expr_type);
    if (vconst && expr != type->kind) {
        LVALUE lval = {0};

        clearstage(before, 0);
        lval.ltype = type;
        lval.val_type = type->kind;
        lval.const_val = val;
        load_constant(&lval);
    } else {
        if (ispointer(expr_type) && !ispointer(type)) {
            UT_string *str;

            utstring_new(str);
            utstring_printf(str,"Incompatible pointer type to non-pointer. From ");
            type_describe(expr_type, str);
            utstring_printf(str, " to ");
            type_describe(type, str);
            warningfmt("incompatible-pointer-types","%s", utstring_body(str));
            utstring_free(str);
        }
        if (before == NULL)
            force(type->kind, expr, type->isunsigned, expr_type->isunsigned, 0, type->isbool);
        clearstage(before, start);
        if (before != NULL) {
            int saved = narrow_byte_unop;

            narrow_byte_unop = 0;
            force(type->kind, expr, type->isunsigned, expr_type->isunsigned, 0, type->isbool);
            narrow_byte_unop = saved;
        }
    }
    nc_put(type);
    nc_leave();
    if (dump)
        emit_zero_bytes(type->size > 0 ? type->size : 1);
    return 1;
}

/* A string literal was accepted as a whole pointer leaf. An operator
   after it (`"ab" + 1`) is the rest of the expression. */
static int nc_leaf_continues(void)
{
    int p;

    p = lptr;
    while (line[p] == ' ' || line[p] == '\t')
        p++;
    switch (line[p]) {
    case '+': case '-': case '*': case '/': case '%':
    case '&': case '|': case '^': case '<': case '>':
    case '=': case '?': case '[': case '!': case '~':
        return 1;
    default:
        return 0;
    }
}

int nc_auto_fixed(Type *type)
{
    Type *last;
    int n;

    if (type == NULL || type->size <= 0)
        return 0;
    if (type->kind == KIND_ARRAY)
        return type->len > 0;
    if (type->kind != KIND_STRUCT || type->tag == NULL)
        return 0;
    n = array_len(type->tag->fields);
    if (n <= 0)
        return 1;
    last = array_get_byindex(type->tag->fields, n - 1);
    if (last && last->kind == KIND_ARRAY && (last->size < 0 || last->len < 0))
        return 0;
    return 1;
}

void nc_auto_begin(SYMBOL *sym)
{
    nc_auto = 1;
    nc_sym = sym;
    nc_base = 0;
    nc_runtime = 0;
    nc_opaque = 0;
    nc_saw_bf = 0;
    nc_pend_n = 0;
    if (nc_stores)
        discardbuffer(nc_stores);
    nc_stores = startbuffer(1);
    suspendbuffer();
}

void nc_auto_end(void)
{
    if (!nc_auto)
        return;
    if (nc_runtime && (nc_opaque || nc_saw_bf))
        errorfmt("Non-constant initialiser is not supported for this aggregate", 1);
    if (nc_stores) {
        if (nc_runtime)
            clearbuffer(nc_stores);
        else
            discardbuffer(nc_stores);
        nc_stores = NULL;
    }
    FREENULL(nc_pend);
    nc_pend_n = 0;
    nc_pend_cap = 0;
    nc_auto = 0;
    nc_sym = NULL;
    nc_runtime = 0;
    nc_base = 0;
    nc_opaque = 0;
    nc_saw_bf = 0;
}

/* `...` is three member-access dots to the expression parser. A `]` stops a
   constant-expression and is not consumed, so park a range behind one and
   put the dots back afterwards. Returns the index of the parked `...`, or -1. */
static int shield_ellipsis(void)
{
    int p = lptr;
    int depth = 0;

    while (line[p] != 0) {
        char c = line[p];

        if (c == '(' || c == '[')
            depth++;
        else if ((c == ')' || c == ']') && depth > 0)
            depth--;
        else if (depth == 0 && c == ']')
            return -1;
        else if (depth == 0 && c == '.' && line[p + 1] == '.' && line[p + 2] == '.') {
            line[p] = ']';
            line[p + 1] = ' ';
            line[p + 2] = ' ';
            return p;
        }
        p++;
    }
    return -1;
}

static void unshield_ellipsis(int p)
{
    if (p < 0)
        return;
    line[p] = '.';
    line[p + 1] = '.';
    line[p + 2] = '.';
}

/*
 * initialise structure (also called by init())
 *
 * Pads out to the size of the structure.
 * `implied` is 1 when a designator chain (.a.b, .a[2]) already selected this
 * aggregate: parse one element and do not eat the comma that follows it.
 * `elide` is 1 when this aggregate has no braces of its own (C90 6.5.7).
 * Members are taken from the enclosing list. The comma after the last
 * member stays with that list, and a designator there belongs to it.
 * Each element is captured. Out-of-order designators are replayed by offset.
 * Backward bitfield designators stay rejected: a packed unit cannot be patched
 * from a per-member text span. Overlapping bits in that unit are rejected too.
 */
static int str_init2(Type *tag, int implied, int elide)
{
    int sz = 0;
    Type   *ptr;
    int     i;
    int     last_offset = -1;
    int     num_fields = tag->isstruct ? array_len(tag->fields) : 1;
    int     nfld_all = array_len(tag->fields);
    int     bitfield_value = 0;
    int     had_bitfield = 0;
    int     bit_used = 0;
    int     has_bf = 0;
    int     nelem = 0;
    int     prev_i = -1;
    int     designated = 0;
    int     reorder = 0;
    InitSpans recs = {0};
    t_buffer *cap;
    char   *base;

    for (i = 0; tag->isstruct && i < num_fields; i++) {
        Type *f = array_get_byindex(tag->fields, i);

        if (f && f->bit_size > 0) {
            has_bf = 1;
            nc_saw_bf = 1;
            break;
        }
    }
    cap = startbuffer(1);

    /* After a designator the list can name an earlier field again, so it may
       run on past the last field. A union has one positional member; a
       designator after that member still names a union member. */
    for (i = 0; ; i++) {
        if (i >= num_fields && !(designated && !implied)) {
            if (tag->isstruct || implied || elide || nelem == 0)
                break;
            if (!comma_then_designator() && !see_designator())
                break;
        }
        int chain = 0;
        int rec_start;
        int dot_pos;

        ptr = i < num_fields ? array_get_byindex(tag->fields, i) : NULL;

        if (rcmatch('}'))
            break;
        if (nelem != 0) {
            /* An elided member list does not own the comma in front of
               a designator. That designator names the enclosing object. */
            if (elide && comma_then_designator())
                break;
            if (!cmatch(','))
                break;
            if (rcmatch('}'))
                break;
        }
        if (elide && (see_designator() || rcmatch('[')))
            break;
        if (ptr == NULL && !see_designator()) {
            if (!rcmatch('}'))
                errorfmt("Too many initialisers for structure", 1);
            break;
        }

        if (ptr && ptr->offset == last_offset) {
            had_bitfield = ptr->bit_offset + ptr->bit_size;
            if (add_bitfield(ptr, &bitfield_value)) {
                claim_bitfield(ptr, &bit_used);
                nelem++;
                continue;
            }
        } else if (ptr && had_bitfield) {
            sz = ptr->offset;
            dump_bitfield_run(last_offset, had_bitfield, bitfield_value, ptr->offset);
            had_bitfield = 0;
            bitfield_value = 0;
            bit_used = 0;
        }

        if (see_designator()) {
            char declname[NAMESIZE];
            int j;
            Type *ptr2 = NULL;

            dot_pos = lptr;
            needchar('.');
            symname(declname);
            designated = 1;

            for (j = 0; j < nfld_all; j++) {
                ptr2 = array_get_byindex(tag->fields, j);

                if (strcmp(ptr2->name, declname) == 0) {
                    if (j < i && has_bf) {
                        errorfmt("Only forward referenced designated specifiers are supported for bitfields", 1);
                    } else {
                        int skip = ptr ? ptr2->offset - ptr->offset : -1;

                        if (skip > 0 && had_bitfield == 0) {
                            defstorage();
                            outdec(skip);
                            nl();
                            sz += skip;
                        }
                        i = j;
                        ptr = ptr2;
                        if (rcmatch('.') || rcmatch('['))
                            chain = 1;
                        else
                            needchar('=');
                        break;
                    }
                } else {
                    ptr2 = NULL;
                }
            }
            if (ptr2 == NULL) {
                /* A member of an anonymous struct is named as a member of the
                   enclosing one. The sub-list takes the designator. */
                for (j = 0; j < nfld_all; j++) {
                    Type *anon = array_get_byindex(tag->fields, j);
                    Type *found;

                    if (anon->name[0] != 0 || anon->kind != KIND_STRUCT || anon->tag == NULL)
                        continue;
                    found = find_tag_field(anon->tag, declname, NULL);
                    if (found == NULL)
                        continue;
                    if (j < i && has_bf) {
                        errorfmt("Only forward referenced designated specifiers are supported for bitfields", 1);
                    } else if (ptr && ptr->offset < anon->offset && had_bitfield == 0) {
                        defstorage();
                        outdec(anon->offset - ptr->offset);
                        nl();
                        sz += anon->offset - ptr->offset;
                    }
                    lptr = dot_pos;
                    i = j;
                    ptr = ptr2 = anon;
                    chain = 1;
                    break;
                }
            }
            if (ptr2 == NULL)
                errorfmt("Unknown structure member %s", 1, declname);

            if (ptr->bit_size == 0 && had_bitfield) {
                dump_bitfield_run(last_offset, had_bitfield, bitfield_value, ptr->offset);
                sz = ptr->offset;
                had_bitfield = 0;
                bitfield_value = 0;
                bit_used = 0;
            }
        }

        if (i <= prev_i)
            reorder = 1;
        prev_i = i;

        if (ptr->bit_size) {
            if (had_bitfield && ptr->offset != last_offset) {
                dump_bitfield_run(last_offset, had_bitfield, bitfield_value, ptr->offset);
                had_bitfield = 0;
                bitfield_value = 0;
                bit_used = 0;
            }
            sz = ptr->offset;
            last_offset = ptr->offset;
            had_bitfield = ptr->bit_offset + ptr->bit_size;
            if (add_bitfield(ptr, &bitfield_value))
                claim_bitfield(ptr, &bit_used);
            nelem++;
            if (implied)
                break;
            continue;
        }

        last_offset = ptr->offset;
        sz += ptr->size == -1 ? 0 : ptr->size;
        rec_start = bufferlen(cap);
        {
            int saved_base = nc_base;

            if (nc_auto)
                nc_base += ptr->offset;
            if (ptr->kind == KIND_STRUCT) {
                if (chain) {
                    str_init2(ptr->tag, 1, 0);
                } else if (cmatch('{')) {
                    str_init(ptr->tag);
                    needchar('}');
                } else {
                    str_init2(ptr->tag, 0, 1);
                }
            } else if (ptr->kind == KIND_ARRAY && ptr->ptr->kind != KIND_CHAR) {
                if (chain) {
                    agg_init2(ptr, 0, 1, 0);
                } else if (cmatch('{')) {
                    agg_init(ptr, ptr->size == -1 && i == num_fields - 1);
                    needchar('}');
                } else if (wide_int_element(ptr->ptr) && see_wide_string()) {
                    /* A wide string is the whole array, not one element. */
                    init(ptr, 1);
                } else {
                    agg_init2(ptr, ptr->size == -1 && i == num_fields - 1, 0, 1);
                }
            } else if (ptr->kind == KIND_ARRAY && ptr->ptr->kind == KIND_CHAR) {
                /* A string is the whole array. Braces are that array's
                   list. Anything else is one character per enclosing
                   element, and the string is not split into characters. */
                if (chain) {
                    agg_init2(ptr, 0, 1, 0);
                } else if (cmatch('{')) {
                    agg_init(ptr, 0);
                    needchar('}');
                } else if (rcmatch('"') || see_wide_string()) {
                    init(ptr, 1);
                } else {
                    agg_init2(ptr, 0, 0, 1);
                }
            } else {
                init(ptr, 1);
            }
            if (nc_auto)
                nc_base = saved_base;
        }
        spans_add(&recs, i, rec_start, bufferlen(cap), chain);
        nelem++;
        if (implied)
            break;
    }
    if (!implied && !elide)
        swallow(",");

    /* Union members share offset 0, so a later designator replaces the
       earlier one even when its index is higher. */
    if (!tag->isstruct && recs.n > 1)
        reorder = 1;

    if (had_bitfield)
        sz += dump_bitfield_run(last_offset, had_bitfield, bitfield_value, -1);

    if (sz < tag->size) {
        defstorage();
        outdec(tag->size - sz);
        nl();
    }

    suspend_capture(cap);
    base = cap->start;
    if (reorder && !has_bf && !tag->isstruct) {
        /* Union members share offset 0. The last designator is the value. */
        if (recs.n > 0) {
            InitSpan *r = &recs.r[recs.n - 1];
            Type *f = array_get_byindex(tag->fields, r->idx);
            int fsz = (f && f->size > 0) ? f->size : 0;

            replay_text(base, r->start, r->end);
            emit_zero_bytes(tag->size - fsz);
        } else {
            emit_zero_bytes(tag->size);
        }
    } else if (reorder && !has_bf) {
        int pos = 0;
        int k;

        for (k = 0; k < num_fields; k++) {
            Type *f = array_get_byindex(tag->fields, k);
            InitSpan *r = spans_find(&recs, k);
            int fsz = (f->size < 0) ? 0 : f->size;

            if (f->offset > pos) {
                emit_zero_bytes(f->offset - pos);
                pos = f->offset;
            }
            if (r)
                replay_text(base, r->start, r->end);
            else
                emit_zero_bytes(fsz);
            pos += fsz;
        }
        emit_zero_bytes(tag->size - pos);
    } else {
        replay_capture(cap);
    }
    discardbuffer(cap);
    FREENULL(recs.r);
    return tag->size;
}

int str_init(Type *tag)
{
    return str_init2(tag, 0, 0);
}


/*
 * initialise aggregate
 *
 * Designators: `[3] = x`, `[1 ... 4] = x` (GNU range) and chains such as
 * `[2].f = x` or `[1][2] = x`. A chain parses one element of the selected
 * aggregate (`implied`). `elide` is 1 when this array has no braces of its
 * own: take elements from the enclosing list, and leave the comma after
 * the last one. A full array stops before that comma. Elements are
 * captured, then laid out by index when they arrived out of order or as
 * a range.
 */
static int agg_init2(Type *type, int isflexible, int implied, int elide)
{
    int done = 0;
    int cur = 0;
    int maxcur = 0;
    int size = 0;
    int esz = type->ptr ? type->ptr->size : 0;
    int reorder = 0;
    InitSpans recs = {0};
    t_buffer *cap = startbuffer(1);
    char *base;

    while (1) {
        int chain = 0;
        int lo, hi;
        int rec_start;
        int saved_base = nc_base;
        int pend_mark = nc_pend_n;

        if (rcmatch('}'))
            break;
        if (type->len > 0 && cur >= type->len && !rcmatch('['))
            break;

        lo = hi = cur;
        if (type->kind == KIND_ARRAY && rcmatch('[')) {
            double v;
            Kind vt;

            needchar('[');
            {
                int ell = shield_ellipsis();

                if (constexpr(&v, &vt, 1) == 0)
                    errorfmt("Expecting constant expression", 1);
                lo = hi = (int)v;
                if (ell >= 0) {
                    unshield_ellipsis(ell);
                    if (match("...") == 0)
                        errorfmt("Expecting constant expression", 1);
                    if (constexpr(&v, &vt, 1) == 0)
                        errorfmt("Expecting constant expression", 1);
                    hi = (int)v;
                }
            }
            needchar(']');
            if (lo < 0 || hi < lo || (type->len > 0 && hi >= type->len))
                errorfmt("Array designator is out of range", 1);
            if (lo < cur || hi > lo)
                reorder = 1;
            else if (lo > cur) {
                emit_zero_bytes((lo - cur) * esz);
                size += (lo - cur) * esz;
            }
            cur = lo;
            if (rcmatch('.') || rcmatch('['))
                chain = 1;
            else
                needchar('=');
        }

        saved_base = nc_base;
        pend_mark = nc_pend_n;
        if (nc_auto && esz > 0)
            nc_base += lo * esz;
        rec_start = bufferlen(cap);
        if (type->kind == KIND_ARRAY && type->ptr->kind == KIND_STRUCT) {
            if (!chain && done == 0 && type->len > 0 && take_lone_zero_closer()) {
                if (nc_auto)
                    nc_base = saved_base;
                break;
            }
            if (chain) {
                size += str_init2(type->ptr->tag, 1, 0);
            } else if (cmatch('{')) {
                size += str_init(type->ptr->tag);
                needchar('}');
            } else {
                size += str_init2(type->ptr->tag, 0, 1);
            }
            cur++;
        } else if (type->ptr && type->ptr->kind == KIND_ARRAY) {
            if (type->ptr->ptr->kind != KIND_CHAR) {
                if (chain) {
                    size += agg_init2(type->ptr, isflexible, 1, 0);
                } else if (cmatch('{')) {
                    size += agg_init(type->ptr, isflexible);
                    needchar('}');
                } else if (wide_int_element(type->ptr->ptr) && see_wide_string()) {
                    size += init(type->ptr, 1);
                } else {
                    size += agg_init2(type->ptr, isflexible, 0, 1);
                }
            } else {
                char needbrace = 0;

                if (cmatch('{'))
                    needbrace = 1;
                if (rcmatch('"') || see_wide_string()) {
                    size += init(type->ptr, 1);
                    /* {"ab",} — the string is the whole row. */
                    if (needbrace)
                        cmatch(',');
                } else if (needbrace)
                    size += agg_init(type->ptr, isflexible);
                else
                    size += agg_init2(type->ptr, isflexible, 0, 1);
                if (needbrace)
                    needchar('}');
            }
            cur++;
        } else {
            char needbrace = 0;

            if (cmatch('{'))
                needbrace = 1;
            /* { L"..." } is the whole array of 16-bit integers, the
               same way { "..." } is the whole char array. An array of
               pointers, structs or unions is a list, not those units. */
            if (type->kind == KIND_ARRAY && wide_int_element(type->ptr) && see_wide_string())
                size += init(type, 1);
            else if (type->kind == KIND_ARRAY && type->ptr->kind == KIND_CHAR &&
                (rcmatch('"') || see_wide_string()))
                size += init(type, 1);
            else
                size += init(type->ptr, 1);
            if (needbrace)
                needchar('}');
            cur++;
        }
        if (nc_auto)
            nc_base = saved_base;
        if (nc_auto && hi > lo && esz > 0) {
            if (nc_runtime) {
                int k;

                for (k = lo + 1; k <= hi; k++)
                    nc_copy_bytes(saved_base + lo * esz, saved_base + k * esz, esz);
            } else {
                nc_pend_repeat(pend_mark, esz, hi - lo + 1);
            }
        }
        if (hi > lo)
            cur = hi + 1;
        {
            int k;

            for (k = lo; k <= hi; k++)
                spans_add(&recs, k, rec_start, bufferlen(cap), chain);
        }
        if (cur > maxcur)
            maxcur = cur;
        done++;
        if (implied)
            break;
        /* The enclosing list owns the comma after a full elided array,
           and the comma in front of a designator. */
        if (elide && type->len > 0 && cur >= type->len && !rcmatch('['))
            break;
        if (elide && comma_then_designator())
            break;
        if (cmatch(',') == 0)
            break;
        blanks();
    }
    if (type->len != -1) {
        /* A backward designator counts the skipped holes and the value,
           so the running total can pass the real size. The image is the
           declared size either way. */
        if (!reorder && size < type->size)
            size += dumpzero(1, type->size - size);
        size = type->size;
    } else if (!isflexible) {
        if (reorder)
            size = maxcur * esz;
        type->size = size;
        if (type->ptr->size > 0)
            type->len = size / type->ptr->size;
    }

    suspend_capture(cap);
    base = cap->start;
    if (reorder) {
        int n = type->len != -1 ? type->len : maxcur;
        int k;

        for (k = 0; k < n; k++) {
            InitSpan *r = spans_find(&recs, k);

            if (r)
                replay_text(base, r->start, r->end);
            else
                emit_zero_bytes(esz);
        }
        if (type->len != -1 && esz > 0 && type->size > n * esz)
            emit_zero_bytes(type->size - n * esz);
    } else {
        replay_capture(cap);
    }
    discardbuffer(cap);
    FREENULL(recs.r);
    return size;
}

int agg_init(Type *type, int isflexible)
{
    return agg_init2(type, isflexible, 0, 0);
}

/* One literal piece at lptr: "..." or L"...". An incomplete piece
   is not a string. The caller rewinds the line. */
static int skip_string_piece(void)
{
    if (ch() == 'L' && nch() == '"')
        lptr++;
    if (ch() != '"')
        return 0;
    lptr++;
    while (ch() && ch() != '"') {
        if (ch() == '\\' && nch())
            lptr++;
        if (ch())
            lptr++;
    }
    if (ch() != '"')
        return 0;
    lptr++;
    blanks();
    return 1;
}

/* Parentheses that wrap only the literal at lptr. (L"AB") is 1.
   L"AB" is 0. Adjacent pieces are one literal: L"AB" L"CD" is 0
   and (L"AB" L"CD") is 1. (L"AB" + 1) is not a wrap. The tokens
   stay put. */
static int string_wrap_count(void)
{
    int wraps = 0;
    int i;
    int ok = 1;

    line_spec_begin();
    while (ok && rcmatch('(')) {
        lptr++;
        wraps++;
    }
    if (!skip_string_piece())
        ok = 0;
    else {
        /* L"AB" L"CD" is one operand. qstr() still rejects a wide
           piece next to a narrow piece. */
        while (ok && (ch() == '"' || (ch() == 'L' && nch() == '"'))) {
            if (!skip_string_piece())
                ok = 0;
        }
        for (i = 0; ok && i < wraps; i++) {
            if (ch() != ')')
                ok = 0;
            else {
                lptr++;
                blanks();
            }
        }
    }
    line_spec_reject();
    return ok ? wraps : -1;
}

/* Closing parentheses still to read after the literal. */
static int str_wraps;

/*
 * A cast to a pointer type in front of a string literal is an address
 * constant for a static initialiser. qstr() handles the literal itself,
 * so drop the cast before the literal is looked for. Parentheses around
 * the literal count: (char *)(L"AB") is the same cast.
 */
static Type *skip_pointer_cast_to_string(void)
{
    Type *found = NULL;
    Type *ctype;
    int wraps;

    str_wraps = 0;
    /* blanks() reads the next line once this one is spent. Restoring
       lptr alone leaves that line in the buffer, and the saved column
       then points at the wrong character. `(unsigned)` then
       `(int *)BASE + 1` is not a cast of a string. The operand line
       has to come back for the leaf. */
    line_spec_begin();
    if (!rcmatch('(')) {
        line_spec_reject();
        return found;
    }
    lptr++;
    if (!ch() || (ctype = parse_abstract_type(')')) == NULL) {
        line_spec_reject();
        return found;
    }
    needchar(')');
    blanks();
    if (!(ispointer(ctype) || ctype->kind == KIND_ARRAY)) {
        line_spec_reject();
        return found;
    }
    wraps = string_wrap_count();
    if (wraps < 0) {
        line_spec_reject();
        return found;
    }
    line_spec_accept();
    diagnose_incomplete_array_cast(ctype);
    str_wraps = wraps;
    while (wraps > 0) {
        needchar('(');
        blanks();
        wraps--;
    }
    found = ctype;
    return found;
}

/*
 * evaluate one initialiser
 *
 * if dump is TRUE, dump literal immediately
 * save character string in litq to dump later
 * this is used for structures and arrays of pointers to char, so that the
 * struct or array is built immediately and the char strings are dumped later
 */
static int init_leaf(Type *type, int dump);

/* Byte step of a static pointer sum. A cast on the operand of + or -
   is that addition's type. A cast outside parentheses is not: the
   caller passes a null leading cast, and the symbol's element size
   applies, including an incomplete array. &object, &member and
   &array step by the addressed type. The array is not decayed, so
   that step is the whole array. A non-positive size stays one byte. */
static int init_ptr_step(Type *symbol, Type *addr_type, int gotref,
                         Type *leading_cast, Type *trailing_cast)
{
    Type *cast = NULL;
    Type *elem = NULL;
    int step;

    if (leading_cast && ispointer(leading_cast))
        cast = leading_cast;
    else if (trailing_cast && ispointer(trailing_cast))
        cast = trailing_cast;
    if (cast)
        elem = cast->ptr;
    else if (gotref && addr_type) {
        step = addr_type->size;
        return step > 0 ? step : 1;
    } else if (symbol && symbol->ptr &&
               (ispointer(symbol) || symbol->kind == KIND_ARRAY))
        elem = symbol->ptr;
    if (elem == NULL || elem->size <= 0)
        return 1;
    return elem->size;
}

/* Bytes one subscript adds. An array uses its element size. A
   pointer uses the type it points at, not the width of the pointer. */
static int init_index_step(Type *cur)
{
    if (cur == NULL)
        return 1;
    if (cur->kind == KIND_ARRAY && cur->len > 0 && cur->size > 0)
        return cur->size / cur->len;
    if (cur->ptr && cur->ptr->size > 0)
        return cur->ptr->size;
    if (cur->size > 0)
        return cur->size;
    return 1;
}

/* +/- on an address. Each operand is one term, so the step applies
   on the left: p - 1 - 1 moves two elements. */
static int init_add_offset(int step)
{
    int offset = 0;

    if (step <= 0)
        step = 1;
    for (;;) {
        int sign;
        double value;
        Kind valtype;

        if (cmatch('+'))
            sign = 1;
        else if (cmatch('-'))
            sign = -1;
        else
            break;
        if (!constexpr_term(&value, &valtype))
            break;
        offset += sign * (int)value * step;
    }
    return offset;
}

/* Byte step of a decayed string literal. A cast written directly
   in front of the quotes selects that element: a pointer's target,
   or an array's element. (char[4])L"AB" + 2 is two bytes. */
static int init_str_decay_step(Type *cast)
{
    if (cast && cast->ptr && cast->ptr->size > 0 &&
        (ispointer(cast) || cast->kind == KIND_ARRAY))
        return cast->ptr->size;
    /* A wide string decays to int *. One step is one code unit. */
    if (literal_elem_size() == 2)
        return 2;
    return 1;
}

/* &L"..." is the array. void * and a pointer to an array of
   wide units take that address. int (*)[3] and short (*)[3]
   are that array. A 2-byte struct, a char array, and a
   pointer to one unit are not. */
static int wide_addr_target(Type *type)
{
    Type *to;

    if (type == NULL || !ispointer(type))
        return 0;
    to = type->ptr;
    if (to == NULL || to->kind == KIND_VOID)
        return 1;
    if (to->kind == KIND_ARRAY && wide_int_element(to->ptr))
        return 1;
    return 0;
}

/* array_addr is &L"..." with no subscript. Anything else is one
   wide unit: the decayed literal, or &L"..."[i]. */
int wide_lit_ptr_target(Type *type, int array_addr)
{
    Type *to;

    if (array_addr)
        return wide_addr_target(type);
    if (type == NULL || !ispointer(type))
        return 0;
    to = type->ptr;
    return to == NULL || to->kind == KIND_VOID || wide_int_element(to);
}

/* &"lit"[i] +/- n. A subscript is a character index. A later +/-
   steps by a cast, by one byte after a subscript, or by the whole
   literal while the address is still the array. */
static int init_amp_string(Type *type, Type *leading, Type *trailing,
                           int parencount)
{
    double value;
    int sz;
    int32_t ivalue;
    int offset = 0;
    int did = 0;
    int step;
    int elem;

    sz = qstr(&value);
    if (sz < 0) {
        errorfmt("Expecting a string literal", 1);
        return 2;
    }
    sz++;
    elem = literal_elem_size();
    while (rcmatch('[')) {
        double val;
        Kind vt;

        needchar('[');
        constexpr(&val, &vt, 1);
        needchar(']');
        /* A subscript of a wide string is a wchar_t index. */
        offset += (int)val * elem;
        did = 1;
    }
    /* No subscript: the address is the array. A subscript is one
       wide unit, so int * and short * take it. A cast converts. */
    if (elem == 2 && ispointer(type) && !wide_lit_ptr_target(type, !did) &&
        !(leading && (ispointer(leading) || leading->kind == KIND_ARRAY)) &&
        !(trailing && (ispointer(trailing) || trailing->kind == KIND_ARRAY)))
        errorfmt("Cannot initialise a pointer from a wide string", 1);
    if (parencount == 0 && leading && ispointer(leading) &&
        leading->ptr && leading->ptr->size > 0)
        step = leading->ptr->size;
    else if (trailing && ispointer(trailing) &&
             trailing->ptr && trailing->ptr->size > 0)
        step = trailing->ptr->size;
    else if (did)
        step = elem;
    else if (sz > 0)
        step = sz * elem;
    else
        step = 1;
    offset += init_add_offset(step);
    ivalue = 0;
    storeq(sz * elem, glbq + (int)value, &ivalue);
    gltptr = 0;
    defword();
    printlabel(lit_label(ivalue));
    outbyte('+');
    outdec(ivalue - lit_base(lit_label(ivalue)) + offset);
    nl();
    nc_note_str(type, lit_label(ivalue), ivalue - lit_base(lit_label(ivalue)) + offset);
    return 2;
}

static int init(Type *type, int dump)
{
    return init_leaf(type, dump);
}

/* 1 when nothing but space remains. blanks() would then replace
   line[], and an index saved on this line would point at the next. */
static int init_line_spent(int from)
{
    int i = from;

    while (line[i] == ' ' || line[i] == '\t' || line[i] == '\r'
           || line[i] == '\v' || line[i] == '\f' || line[i] == '\n')
        i++;
    return line[i] == 0;
}

/* The next token is an identifier. The line read to see it is put back. */
static int init_next_is_name(void)
{
    int name;

    line_spec_begin();
    blanks();
    name = alpha(ch());
    line_spec_reject();
    return name;
}

/* The next token is a digit or '('. The line read to see it is put back.
   A pointer cast with that operand is parsed again from the cast, so
   the tail scales. A name stays on the symbol path. */
static int init_next_scaled_operand(void)
{
    int yes;

    line_spec_begin();
    blanks();
    yes = (ch() == '(' || (ch() >= '0' && ch() <= '9'));
    line_spec_reject();
    return yes;
}

/* Read the next source line without losing it. A tail may begin
   there. The caller rejects the frame, which puts the line back. */
static int cast_tail_next_line(int *started, int *guard)
{
    if (eof)
        return 0;
    if (*guard >= 100000)
        return 0;
    if (*started == 0) {
        line_spec_begin();
        *started = 1;
    }
    (*guard)++;
    preprocess();
    return line[0] != 0;
}

/* 1 when + or - binds outside the cast operand.
   `(unsigned)(int *)0x4000 + 1` is that tail: the cast binds
   tighter than +, and parsing after the cast would scale the
   pointer. The + in `(unsigned)((int *)0x4000 + 1)` is inside
   the parentheses. A leading + or - is the operand. ++, --,
   +=, -= and -> are not the tail. `(unsigned char)300` and
   `(int[])0` have none, so the cast stays killed and is not
   parsed again. A newline is whitespace, so the operator may
   start on the next line. A depth-0 comma, semicolon or brace
   still ends the scan. */
static int cast_tail_outside(int from)
{
    int i = from;
    int depth = 0;
    int have = 0;
    int started = 0;
    int guard = 0;
    int result = 0;

    for (;;) {
        char c;
        char n;

        if (line[i] == 0) {
            if (!cast_tail_next_line(&started, &guard))
                break;
            i = 0;
            continue;
        }
        c = line[i];
        n = line[i + 1];

        if (c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f'
            || c == '\n') {
            i++;
            continue;
        }
        /* A backslash at the end of the line is a phase-2 splice.
           It is whitespace: the next line does not start a new operand. */
        if (c == '\\' && (n == 0 || n == '\n')) {
            if (n == '\n') {
                i += 2;
                continue;
            }
            if (!cast_tail_next_line(&started, &guard))
                break;
            i = 0;
            continue;
        }
        if (c == '"' || c == '\'') {
            i++;
            while (line[i] != 0 && line[i] != '\n' && line[i] != c) {
                if (line[i] == '\\' && line[i + 1] != 0)
                    i++;
                i++;
            }
            if (line[i] != c)
                break;
            i++;
            have = 1;
            continue;
        }
        if (c == '(' || c == '[') {
            depth++;
            have = 0;
            i++;
            continue;
        }
        if (c == ')' || c == ']') {
            if (depth == 0)
                break;
            depth--;
            have = 1;
            i++;
            continue;
        }
        if (c == '+' || c == '-') {
            if (n == c || n == '=' || (c == '-' && n == '>')) {
                /* Prefix ++ still wants an operand. Postfix does not. */
                if (n == c && have)
                    have = 1;
                else
                    have = 0;
                i += 2;
                continue;
            }
            if (depth == 0 && have) {
                result = 1;
                break;
            }
            have = 0;
            i++;
            continue;
        }
        if (depth == 0 && (c == ',' || c == ';' || c == '}'))
            break;
        /* ~ ! and unary * & keep the operand pending. A name, a
           digit or a dot finishes a primary. */
        if (have == 0 && (c == '~' || c == '!' || c == '*' || c == '&')) {
            i++;
            continue;
        }
        if (c == '_' || c == '.' || (c >= '0' && c <= '9')
            || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
            have = 1;
        else if (depth == 0)
            have = 0;
        i++;
    }
    if (started)
        line_spec_reject();
    return result;
}

/* 1 when the leaf is a constant. The store and the miss stay
   with the caller: this helper cannot see those labels. */
static int init_const_attempt(double *value, uint64_t *int_value,
                              int *int_value_valid, Kind *valtype,
                              Type *type)
{
    return constexpr_exact(value, int_value, int_value_valid, valtype,
                           (nc_auto && nc_scalar(type)) ? 0 : 1, NULL);
}

static int init_leaf(Type *type, int dump)
{
    double value;
    uint64_t int_value = 0;
    int int_value_valid = 0;
    Kind   valtype;
    int sz = 0; /* number of chars in queue */
    int klptr, parencount;
    Type *trailing_cast = NULL;
    Type *str_cast;
    int lit_mark = gltptr;
    int leaf_start = lptr;

    str_cast = skip_pointer_cast_to_string();
    if ((sz = qstr(&value)) != -1) {
        int elem = literal_elem_size();

        while (str_wraps > 0) {
            needchar(')');
            str_wraps--;
        }
        sz++;
        if ( type->kind == KIND_ARRAY ) {
            if (type->ptr != NULL && type->ptr->isbool)
                errorfmt("Cannot initialise a _Bool array from a string", 1);
            /* A wide string initialises an array of 16-bit integers.
               A pointer, struct or union element is not that array. */
            if (elem == 2 && !wide_int_element(type->ptr)) {
                errorfmt("Cannot initialise an array from a wide string", 1);
                gltptr = lit_mark;
                if (type->size > 0) {
                    dumpzero(1, type->size);
                    return type->size;
                }
                return 0;
            }
            /* Inline string bytes are not a scalar leaf. A run-time sibling
               cannot rebuild them from the side buffer. */
            if (nc_auto)
                nc_opaque = 1;
            /* Dump the literals where they are, padding out as appropriate */
            if (type->len != -1 && sz - 1 > type->len) {
                /* Ooops, initialised to long a string! Only more characters than elements is worth saying. */
                warningfmt("overlong-initialization","Initialisation too long, truncating!");
            }
            if (type->len != -1 && sz > type->len) {
                /* sz counts the terminating NUL. As in C, the array holds the first len characters and no NUL: for an
                   exact fit (`char a[3] = "abc";`) that is all of them, and for a longer string it is the start of it. */
                sz = type->len;
                /* A narrow string starts at the front of the queue.
                   A wide string may start later; keep only its units. */
                if (elem == 1)
                    gltptr = sz;
                else
                    gltptr = (int)value + sz * elem;
            }
            if (elem == 2)
                dumplits(2, NULL, gltptr - (int)value, glblab, glbq + (int)value);
            else
                dumplits(type->ptr->kind == KIND_CHAR ? 0 : type->ptr->size, NULL, gltptr, glblab, glbq);
            gltptr = 0;
            if ( type->len != -1 ) {
                dumpzero(type->size/ type->len, type->len - sz);
                return type->size;
            }
            type->size = sz * elem;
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
            int extra = 0;

            /* An explicit pointer cast is the conversion. The step
               then follows that cast, including into a char *.
               Without a cast the target is a 16-bit integer. */
            if (elem == 2 && str_cast == NULL && !wide_int_element(type->ptr))
                errorfmt("Cannot initialise a pointer from a wide string", 1);
            /* "ab" is an address constant. At file scope "ab" + n is
               that address plus a scaled step. An automatic initialiser
               with an operator is still the run-time tail. */
            if (nc_auto && nc_leaf_continues()) {
                int queued = gltptr;

                gltptr = lit_mark;
                if (nc_try_runtime(type, leaf_start, dump))
                    return type->size;
                gltptr = queued;
            } else if (!nc_auto)
                extra = init_add_offset(init_str_decay_step(str_cast));
            /* Store the literals in the queue! A wide string is
               2 bytes per unit and may not start at the front. */
            storeq(sz * elem, elem == 2 ? glbq + (int)value : glbq, &ivalue);
            gltptr = 0;
            defword();
            printlabel(lit_label(ivalue));
            outbyte('+');
            outdec(ivalue - lit_base(lit_label(ivalue)) + extra);
            nl();
            nc_note_str(type, lit_label(ivalue), ivalue - lit_base(lit_label(ivalue)) + extra);
            return 2;
        }
    } else {
        /* djm, catch label names in structures (for (*name)() initialisation */
        char sname[NAMESIZE];
        SYMBOL *ptr;
        int   gotref;
        int   leaf_at;
        int   cast_at;
        Type *leading_cast = NULL;

        if ( rmatch2("sizeof") || rmatch2("__builtin_offsetof")) {
            int retry = nc_auto && nc_scalar(type);

            if ( constexpr_exact(&value, &int_value, &int_value_valid,
                                 &valtype, retry ? 0 : 1, NULL) ) {
                goto constdecl;
            }
            if (retry) {
                gltptr = lit_mark;
                if (nc_try_runtime(type, leaf_start, dump))
                    return type->size;
            }
            errorfmt("Expecting a constant expression for static initialisation\n",1);
        }

        /* First token of the leaf, casts included, on this line. */
        leaf_at = lptr;
        cast_at = lptr;

        // Kill any casts
        if (rcmatch('(') ) {
            Type  *ctype;
            int klptr = lptr;

            /* After blanks(), so this is the '(' on the line that holds it. */
            cast_at = lptr;
            lptr++;
            if ( ch() && (ctype = parse_abstract_type(')')) != NULL ) {
                needchar(')');
                diagnose_incomplete_array_cast(ctype);
                leading_cast = ctype;
            } else {
                lptr = klptr;
            }
        }

        /* A cast that ends this line is decided before cmatch() and the
           trailing-cast loop call blanks(). blanks() replaces line[] once
           the line is spent, and an index saved here would point into the
           next line. `(unsigned)` then `(int *)BASE + 1` would be swallowed
           as a trailing cast, and the integer cast would be lost.
           `(int *)` then `0x4000 + 2`, or a parenthesised number, is parsed
           again from the cast so the tail scales. A name stays on the
           symbol path. */
        klptr = lptr;
        if (leading_cast && init_line_spent(klptr)) {
            int take = 0;

            if (!ispointer(leading_cast)) {
                int named = 0;

                if (ispointer(type) || type->kind == KIND_ARRAY)
                    named = init_next_is_name();
                if (!named)
                    take = 1;
            } else if (init_next_scaled_operand()) {
                take = 1;
            }
            if (take) {
                /* No tail: kill an integer cast, as `(unsigned char)300`.
                   A pointer cast is the scale, tail or not. */
                if (!ispointer(leading_cast) && !cast_tail_outside(klptr))
                    lptr = klptr;
                else
                    lptr = cast_at;
                if (init_const_attempt(&value, &int_value, &int_value_valid,
                                       &valtype, type))
                    goto constdecl;
                goto init_leaf_miss;
            }
        }

        gotref = cmatch('&');

        // Might be a cast afterwards as well
        parencount = 0;
        klptr = lptr;
again:
        if (rcmatch('(') ) {
            Type  *ctype;
            lptr++;
            if ( ch() && (ctype = parse_abstract_type(')')) != NULL ) {
                needchar(')');
                /* constexpr rewinds over this cast and parses it again. */
                trailing_cast = ctype;
            } else {
                parencount++;
                goto again;
            }
        }


        if (gotref && (rcmatch('"') || (ch() == 'L' && nch() == '"'))) {
            int n = init_amp_string(type, leading_cast, trailing_cast, parencount);

            while (parencount--)
                needchar(')');
            return n;
        }

        /* blanks() reads the next line once this one is spent.
           cast_tail_outside's index is into this line, so an
           integer cast whose operand starts there is decided
           first. `(unsigned)(int *)` then `BASE + 1` is that
           shape. A pointer destination whose operand is a name
           still uses the symbol path below. */
        if (leading_cast && !ispointer(leading_cast) && init_line_spent(lptr)) {
            int tail = cast_tail_outside(klptr);
            int named = 0;

            if (ispointer(type) || type->kind == KIND_ARRAY)
                named = init_next_is_name();
            if (!named) {
                lptr = tail ? leaf_at : klptr;
                if (init_const_attempt(&value, &int_value, &int_value_valid,
                                       &valtype, type))
                    goto constdecl;
                goto init_leaf_miss;
            }
        }

        /* The trailing cast ends the line. `(int *)(unsigned)` then
           `0x4000 + 2`, or `(BASE)`, is parsed again from the leading
           cast, so the tail scales. A name stays on the symbol path.
           An integer leading cast was decided above, so
           `(unsigned)(int *)` then `0x4000 + 1` stays that integer add. */
        if (trailing_cast && leading_cast && ispointer(leading_cast)
            && init_line_spent(lptr) && init_next_scaled_operand()) {
            lptr = cast_at;
            if (init_const_attempt(&value, &int_value, &int_value_valid,
                                   &valtype, type))
                goto constdecl;
            goto init_leaf_miss;
        }

        /* L'...' is an integer constant. symname() would take the L. */
        blanks();
        if (ch() == 'L' && nch() == '\'') {
            if (constexpr_exact(&value, &int_value, &int_value_valid,
                                &valtype, (nc_auto && nc_scalar(type)) ? 0 : 1, NULL))
                goto constdecl;
            gltptr = lit_mark;
            if (nc_auto && nc_try_runtime(type, leaf_start, dump))
                return type->size;
            errorfmt("Expecting a constant expression for static initialisation\n", 1);
            return type->size > 0 ? type->size : 0;
        }

        if (symname(sname) ) {
            /* A block enumerator hides a global of the same name. */
            ptr = findloc(sname);
            if (ptr == NULL || ptr->ctype == NULL || ptr->ctype->kind != KIND_ENUM)
                ptr = findglb(sname);
            if (ptr) {
                Type *ptype = ptr->ctype;

                /* Actually found sommat..very good! */
                if ( ispointer(type)|| type->kind == KIND_ARRAY ) {
                    diagnose_incomplete_array_cast(trailing_cast);
                    int offset = 0;
                    Type *cur = ptype;
                    int addr_ref = gotref;

                    /* Members and subscripts, then a +/- tail. The
                       tail keeps the step of the address so far.
                       parencount > 0: a cast outside the sum does not
                       set that step. */
                    for (;;) {
                        if (cur && cur->kind == KIND_STRUCT && cur->tag && rcmatch('.')) {
                            char subname[NAMESIZE];
                            Type *member = NULL;
                            int bias = 0;

                            cmatch('.');
                            if (symname(subname) && (member = find_tag_field(cur->tag, subname, &bias))) {
                                offset += member->offset + bias;
                                cur = member;
                            } else {
                                errorfmt("Tag <%s> not found in struct", 1, subname);
                                break;
                            }
                            continue;
                        }
                        if (rcmatch('[')) {
                            double val;
                            Kind idxtype;

                            if (addr_ref == 0) {
                                errorfmt("Initialiser element is not a compile-time constant", 1);
                                break;
                            }
                            if (cur == NULL || !(ispointer(cur) || cur->kind == KIND_ARRAY)) {
                                errorfmt("Cannot subscript a non-pointer", 1);
                                break;
                            }
                            needchar('[');
                            constexpr(&val, &idxtype, 1);
                            needchar(']');
                            offset += init_index_step(cur) * (int)val;
                            if (cur->ptr == NULL) {
                                errorfmt("Cannot subscript a non-pointer", 1);
                                break;
                            }
                            cur = cur->ptr;
                            addr_ref = 1;
                            continue;
                        }
                        break;
                    }
                    if (cur && (rcmatch('+') || rcmatch('-'))) {
                        int step = init_ptr_step(cur, cur, addr_ref,
                            parencount ? NULL : leading_cast, trailing_cast);

                        offset += init_add_offset(step);
                    } 
                    /* a target maps a bank to a far address at run time */
                    if ( ptr->ctype->kind != KIND_FUNC && (ptr->ctype->flags & FARACC) ) {
                        if (nc_try_runtime(type, leaf_at, dump))
                            return type->size;
                        errorfmt("The address of '%s' is not a compile-time constant: it is __banked", 0, ptr->name);
                    }
                    defword();
                    outname(ptr->name, dopref(ptr));
                    outfmt(" + %d",offset);
                    nl();
                    if ( type->isfar || type->kind == KIND_CPTR ) {
                        defbyte(); outdec(0); nl();
                    }
                    nc_note_addr(type, ptr, offset);
                } else if (ptr->type == KIND_ENUM) {
                    /* E3 is a constant. E3 + v, and (E3) + v, are not.
                       Demand 0: a constant leaf still goes to the image,
                       and a run-time tail is parsed again from the leaf. */
                    lptr = klptr;
                    if (constexpr(&value, &valtype, 0))
                        goto constdecl;
                    gltptr = lit_mark;
                    if (nc_try_runtime(type, leaf_start, dump))
                        return type->size;
                    errorfmt("Expecting constant expression", 1);
                } else {
                    diagnose_incomplete_array_cast(trailing_cast);
                    if (nc_try_runtime(type, leaf_at, dump))
                        return type->size;
                    errorfmt("Dodgy declaration (not pointer)", 0);
                    junk();
                }
                while ( parencount--) 
                    needchar(')');
            } else if (strcmp(sname, "nullptr") == 0) {
                /* Not a declared object: the C23 null pointer constant.
                   Rewind so constexpr parses it, casts included. */
                lptr = klptr;
                if (constexpr_exact(&value, &int_value, &int_value_valid,
                                    &valtype, 1, NULL))
                    goto constdecl;
                errorfmt("Expecting a constant expression for static initialisation\n", 1);
            } else {
                diagnose_incomplete_array_cast(trailing_cast);
                if (nc_try_runtime(type, leaf_at, dump))
                    return type->size;
                errorfmt("Unknown symbol: %s", 1, sname);
                junk();
            }
        } else if (rcmatch('}')) {
            lptr = klptr;
            return 0;
        } else if ( /* A pointer cast is part of the constant, so
                      `(int *)0x4000 + 1` is scaled. An integer cast is
                      too when + or - binds outside it. No such tail
                      leaves the cast killed. `(int *)(0x4000 + 1)` is
                      still that sum. */
                    (lptr = (leading_cast && (ispointer(leading_cast)
                             || cast_tail_outside(klptr))) ? leaf_at : klptr),
                    constexpr_exact(&value, &int_value, &int_value_valid,
                                    &valtype, (nc_auto && nc_scalar(type)) ? 0 : 1, NULL)) {
constdecl:
            if (type->isbool)
                value = fold_bool_const(value, &int_value, 1, &int_value_valid);
            check_assign_range(type, value);
            if (dump) {
                /* struct member or array of pointer to char */
                if ( type->kind == KIND_DOUBLE ) {
                    unsigned char  fa[MAX_MANTISSA_SIZE + 1] = { 0 };
                    int      i;
                    int      hex_sign = 0;
                    int      hex_exp = 0;
                    uint64_t hex_sig = 0;
                    int      hex_ok = take_hex_constant(&hex_sign, &hex_exp, &hex_sig);
                    /* It was a float, lets parse the float and then dump it */
                    if ( c_double_strings ) { 
                        output_double_string_load(value);
                    } else {
                        if (hex_ok)
                            hex_pack(c_maths_mode, hex_sign, hex_sig, hex_exp, fa);
                        else
                            dofloat(c_maths_mode,value, fa);
                        defbyte();
                        for ( i = 0; i < c_fp_size; i++ ) {
                            if ( i ) outbyte(',');
                            outdec(fa[i]);
                        }
                    }
                } else if (type->kind == KIND_FLOAT16) {
                    unsigned char  fa[MAX_MANTISSA_SIZE + 1] = { 0 };
                    int      hex_sign = 0;
                    int      hex_exp = 0;
                    uint64_t hex_sig = 0;

                    if (take_hex_constant(&hex_sign, &hex_exp, &hex_sig))
                        hex_pack(MATHS_IEEE16, hex_sign, hex_sig, hex_exp, fa);
                    else
                        dofloat(MATHS_IEEE16, value, fa);
                    defword();
                    outdec(fa[1] << 8 | fa[0]);
                } else if (type->kind == KIND_LONGLONG ){
                    uint64_t raw = int_value_valid ? int_value : (uint64_t)(int64_t)value;
                    uint32_t val = (uint32_t)(raw & 0xffffffff);
                    /* there appears to be a bug in z80asm regarding defq */
                    defbyte();
                    outdec(((uint32_t)val % 65536UL) % 256);
                    outbyte(',');
                    outdec(((uint32_t)val % 65536UL) / 256);
                    outbyte(',');
                    outdec(((uint32_t)val / 65536UL) % 256);
                    outbyte(',');
                    outdec(((uint32_t)val / 65536UL) / 256);
                    nl();
                    val = (uint32_t)(raw >> 32);
                    defbyte();
                    outdec(((uint32_t)val % 65536UL) % 256);
                    outbyte(',');
                    outdec(((uint32_t)val % 65536UL) / 256);
                    outbyte(',');
                    outdec(((uint32_t)val / 65536UL) % 256);
                    outbyte(',');
                    outdec(((uint32_t)val / 65536UL) / 256);
                } else if (type->kind == KIND_LONG ){
                    uint32_t val = (int32_t)(int64_t)value;
                    /* there appears to be a bug in z80asm regarding defq */
                    defbyte();
                    outdec(((uint32_t)val % 65536UL) % 256);
                    outbyte(',');
                    outdec(((uint32_t)val % 65536UL) / 256);
                    outbyte(',');
                    outdec(((uint32_t)val / 65536UL) % 256);
                    outbyte(',');
                    outdec(((uint32_t)val / 65536UL) / 256);
                } else if (type->kind == KIND_CPTR) {
                    uint32_t val = (int32_t)(int64_t)value;
                    defbyte();
                    outdec(((uint32_t)val % 65536UL) % 256);
                    outbyte(',');
                    outdec(((uint32_t)val % 65536UL) / 256);
                    outbyte(',');
                    outdec(((uint32_t)val / 65536UL) % 256);
                } else if ( type->kind == KIND_ACCUM16 ) {
                    uint16_t val = ((int16_t)((value) / (1.0 / 256.0) + ((value) >= 0 ? 0.5 : -0.5)));
                    defword();
                    outdec(val);
                } else if ( type->kind == KIND_ACCUM32) {
                    uint32_t val = ((int32_t)((value) / (1.0 / 65536.0) + ((value) >= 0 ? 0.5 : -0.5)));
                    defbyte();
                    outdec(((uint32_t)val % 65536UL) % 256);
                    outbyte(',');
                    outdec(((uint32_t)val % 65536UL) / 256);
                    outbyte(',');
                    outdec(((uint32_t)val / 65536UL) % 256);
                    outbyte(',');
                    outdec(((uint32_t)val / 65536UL) / 256);
                } else {
                    if (type->kind == KIND_CHAR ) 
                        defbyte();
                    else
                        defword();
                    outdec(value);
                }
                nl();
                nc_note_num(type, value, int_value, int_value_valid);
            }
        } else {
        init_leaf_miss:
            if (nc_auto && nc_scalar(type)) {
                gltptr = lit_mark;
                if (nc_try_runtime(type, leaf_start, dump))
                    return type->size;
            }
            lptr = klptr;
            return 0; // Nothing parsed
        }
    } 
    return type->size;
}


static void output_double_string_load(double value)
{
    int   dumplocation = getlabel();
    LVALUE lval;

    lval.val_type = KIND_DOUBLE;

    postlabel(dumplocation);
    defstorage(); outdec(6); nl();
    
    gen_switch_section(c_init_section);
    lval.const_val = value;
    lval.val_type = KIND_DOUBLE;
    lval.ltype = type_double;
    lval.hex_valid = 0;
    load_constant(&lval);
    immedlit(dumplocation,0); nl();
    callrts("dstore");
    gen_switch_section(c_data_section);
}
