/*
 * Handle initialisation
 */

#include "ccdefs.h"

static void output_double_string_load(double value);
static int init(Type *type, int dump);
static int agg_init(Type *type, int isflexible);
static int agg_init2(Type *type, int isflexible, int implied);
static int str_init2(Type *tag, int implied);

/* A designator is '.' then a member name. Blanks may sit between the dot
   and the name, and the name may start with '_', as symname() accepts. */
static int see_designator(void)
{
    int p;

    if (!rcmatch('.'))
        return 0;
    p = lptr + 1;
    while (line[p] == ' ' || line[p] == '\t')
        p++;
    return alpha(line[p]);
}


/*
 * initialise global object
 */
int initials(const char *dropname, Type *type)
{
    int desize = 0;
    gltptr = 0;
    glblab = getlabel();

    // We can only use rodata_compile (i.e. ROM if double string isn't enabled)
    if ( (type->isconst && !c_double_strings) ||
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

    if (cmatch('{')) {
        /* C23 (N2900): `{}` is zero of the type. A scalar has no members,
           so the empty pair is the whole initialiser (`int n = {}`).
           A pointer to a struct keeps the old brace form: point() then
           the struct image, including when that image is empty. A scalar
           brace list that is not empty stays on the aggregate path. */
        if (type->kind != KIND_STRUCT && type->kind != KIND_ARRAY
            && !(type->kind == KIND_PTR && type->ptr->kind == KIND_STRUCT)
            && rcmatch('}')) {
            desize = dumpzero(1, type->size > 0 ? type->size : 1);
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
    } else {
        // Initialise a single one
        desize = init(type, 1);
    }
    gen_switch_section(currfn && currfn->flags & NONBANKED ? c_home_section : c_code_section);
    return (desize);
}

static int add_bitfield(Type *bitfield, int *value)
{
    Kind valtype;
    double cvalue;

    // Early return if we have a designated initialiser
    if ( rcmatch('.') ) return 0;

    if (constexpr(&cvalue, &valtype, 0)) {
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
 * Each element is captured. Out-of-order designators are replayed by offset.
 * Backward bitfield designators stay rejected: a packed unit cannot be patched
 * from a per-member text span. Overlapping bits in that unit are rejected too.
 */
static int str_init2(Type *tag, int implied)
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
            break;
        }
    }
    cap = startbuffer(1);

    /* After a designator the list can name an earlier field again, so it may
       run on past the last field. */
    for (i = 0; i < num_fields || (designated && !implied); i++) {
        int chain = 0;
        int rec_start;
        int dot_pos;

        ptr = i < num_fields ? array_get_byindex(tag->fields, i) : NULL;

        if (rcmatch('}'))
            break;
        if (nelem != 0) {
            if (!cmatch(','))
                break;
            if (rcmatch('}'))
                break;
        }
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
        if (ptr->kind == KIND_STRUCT) {
            if (chain) {
                str_init2(ptr->tag, 1);
            } else {
                needchar('{');
                str_init(ptr->tag);
                needchar('}');
            }
        } else if (ptr->kind == KIND_ARRAY && ptr->ptr->kind != KIND_CHAR) {
            if (chain) {
                agg_init2(ptr, 0, 1);
            } else {
                needchar('{');
                agg_init(ptr, ptr->size == -1 && i == num_fields - 1);
                needchar('}');
            }
        } else if (ptr->kind == KIND_ARRAY && ptr->ptr->kind == KIND_CHAR) {
            if (chain) {
                agg_init2(ptr, 0, 1);
            } else if (rcmatch('{')) {
                needchar('{');
                agg_init(ptr, 0);
                needchar('}');
            } else {
                init(ptr, 1);
            }
        } else {
            init(ptr, 1);
        }
        spans_add(&recs, i, rec_start, bufferlen(cap), chain);
        nelem++;
        if (implied)
            break;
    }
    if (!implied)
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
    return str_init2(tag, 0);
}


/*
 * initialise aggregate
 *
 * Designators: `[3] = x`, `[1 ... 4] = x` (GNU range) and chains such as
 * `[2].f = x` or `[1][2] = x`. A chain parses one element of the selected
 * aggregate (`implied`). Elements are captured, then laid out by index when
 * they arrived out of order or as a range.
 */
static int agg_init2(Type *type, int isflexible, int implied)
{
    int done = 0;
    int cur = 0;
    int maxcur = 0;
    int size = 0;
    int esz = type->ptr ? type->ptr->size : 0;
    int designated = 0;
    int reorder = 0;
    InitSpans recs = {0};
    t_buffer *cap = startbuffer(1);
    char *base;

    while (1) {
        int chain = 0;
        int lo, hi;
        int rec_start;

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
            designated = 1;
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

        rec_start = bufferlen(cap);
        if (type->kind == KIND_ARRAY && type->ptr->kind == KIND_STRUCT) {
            if (chain) {
                size += str_init2(type->ptr->tag, 1);
            } else {
                if (rcmatch('0') && !designated) {
                    needchar('0');
                    if (rcmatch('}'))
                        break;
                } else if (done == 0 || designated) {
                    needchar('{');
                } else if (cmatch('{') == 0) {
                    break;
                }
                size += str_init(type->ptr->tag);
                needchar('}');
            }
            cur++;
        } else if (type->ptr && type->ptr->kind == KIND_ARRAY) {
            if (type->ptr->ptr->kind != KIND_CHAR) {
                if (chain) {
                    size += agg_init2(type->ptr, isflexible, 1);
                } else {
                    needchar('{');
                    size += agg_init(type->ptr, isflexible);
                    needchar('}');
                }
            } else {
                char needbrace = 0;

                if (cmatch('{'))
                    needbrace = 1;
                if (rcmatch('"'))
                    size += init(type->ptr, 1);
                else
                    size += agg_init(type->ptr, isflexible);
                if (needbrace)
                    needchar('}');
            }
            cur++;
        } else {
            char needbrace = 0;

            if (cmatch('{'))
                needbrace = 1;
            if (type->kind == KIND_ARRAY && type->ptr->kind == KIND_CHAR && rcmatch('"'))
                size += init(type, 1);
            else
                size += init(type->ptr, 1);
            if (needbrace)
                needchar('}');
            cur++;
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
    return agg_init2(type, isflexible, 0);
}

/*
 * A cast to a pointer type in front of a string literal is an address
 * constant for a static initialiser. qstr() handles the literal itself,
 * so drop the cast before the literal is looked for.
 */
static void skip_pointer_cast_to_string(void)
{
    for (;;) {
        int save = lptr;
        Type *ctype;

        if (!rcmatch('('))
            return;
        lptr++;
        if (!ch() || (ctype = parse_expr_type()) == NULL) {
            lptr = save;
            return;
        }
        needchar(')');
        if ((ispointer(ctype) || ctype->kind == KIND_ARRAY) && rcmatch('"')) {
            diagnose_incomplete_array_cast(ctype);
            continue;
        }
        lptr = save;
        return;
    }
}

/*
 * evaluate one initialiser
 *
 * if dump is TRUE, dump literal immediately
 * save character string in litq to dump later
 * this is used for structures and arrays of pointers to char, so that the
 * struct or array is built immediately and the char strings are dumped later
 */
static int init(Type *type, int dump)
{
    double value;
    uint64_t int_value = 0;
    int int_value_valid = 0;
    Kind   valtype;
    int sz = 0; /* number of chars in queue */
    int klptr, parencount;
    Type *trailing_cast = NULL;

    skip_pointer_cast_to_string();
    if ((sz = qstr(&value)) != -1) {
        sz++;
        if ( type->kind == KIND_ARRAY ) {
            /* Dump the literals where they are, padding out as appropriate */
            if (type->len != -1 && sz - 1 > type->len) {
                /* Ooops, initialised to long a string! Only more characters than elements is worth saying. */
                warningfmt("overlong-initialization","Initialisation too long, truncating!");
            }
            if (type->len != -1 && sz > type->len) {
                /* sz counts the terminating NUL. As in C, the array holds the first len characters and no NUL: for an
                   exact fit (`char a[3] = "abc";`) that is all of them, and for a longer string it is the start of it. */
                sz = type->len;
                gltptr = sz;
            }
            dumplits(type->ptr->kind == KIND_CHAR ? 0 : type->ptr->size, NO, gltptr, glblab, glbq);
            gltptr = 0;
            if ( type->len != -1 ) {
                dumpzero(type->size/ type->len, type->len - sz);
                return type->size;
            }
            type->size = sz;
            type->len = sz;
            return sz;
        } else if ( type->kind != KIND_PTR) {
            UT_string  *str;
            utstring_new(str);
            utstring_printf(str,"Can't assign char * to type: ");
            type_describe(type, str);
            errorfmt("%s", 1, utstring_body(str));
            utstring_free(str);            
        } else {
            int32_t ivalue = value;
            /* Store the literals in the queue! */
            storeq(sz, glbq, &ivalue);
            gltptr = 0;
            defword();
            printlabel(litlab);
            outbyte('+');
            outdec(ivalue);
            nl();
            return 2;
        }
    } else {
        /* djm, catch label names in structures (for (*name)() initialisation */
        char sname[NAMESIZE];
        SYMBOL *ptr;
        int   gotref;

        if ( rmatch2("sizeof") || rmatch2("__builtin_offsetof")) {
            if ( constexpr_exact(&value, &int_value, &int_value_valid,
                                 &valtype, 1, NULL) ) {
                goto constdecl;
            }
            errorfmt("Expecting a constant expression for static initialisation\n",1);
        } 
        
        // Kill any casts
        if (rcmatch('(') ) {
            Type  *ctype;
            int klptr = lptr;
            lptr++;
            if ( ch() && (ctype = parse_expr_type()) != NULL ) {
                needchar(')');
                diagnose_incomplete_array_cast(ctype);
            } else {
                lptr = klptr;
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
            if ( ch() && (ctype = parse_expr_type()) != NULL ) {
                needchar(')');
                /* constexpr rewinds over this cast and parses it again. */
                trailing_cast = ctype;
            } else {
                parencount++;
                goto again;
            }
        }


        if (symname(sname) ) {
            if ((ptr = findglb(sname))) {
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
                        int bias = 0;
                        if (symname(subname) && (member = find_tag_field(as_struct_ptype->tag, subname, &bias))) {
                            offset += member->offset + bias;
                        } else {
                            errorfmt("Tag <%s> not found in struct", 1, subname);
                        }
                        as_struct_ptype = member;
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
                            offset = value;
                        }
                    } else if ( cmatch('-') ) {                      
                        if ( constexpr(&value, &valtype, 1) ) {
                            offset = value * -1;
                        }
                    } 
                    defword();
                    outname(ptr->name, dopref(ptr));
                    outfmt(" + %d",offset);
                    nl();
                    if ( type->isfar ) {
                        defbyte(); outdec(0); nl();
                    }
                } else if (ptr->type == KIND_ENUM) {
                    lptr = klptr;
                    constexpr(&value, &valtype, 1);
                    goto constdecl;
                } else {
                    diagnose_incomplete_array_cast(trailing_cast);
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
                errorfmt("Unknown symbol: %s", 1, sname);
                junk();
            }
        } else if (rcmatch('}')) {
            lptr = klptr;
            return 0;
        } else if ( lptr= klptr,
                    constexpr_exact(&value, &int_value, &int_value_valid,
                                    &valtype, 1, NULL)) {
constdecl:
            check_assign_range(type, value);
            if (dump) {
                /* struct member or array of pointer to char */
                if ( type->kind == KIND_DOUBLE ) {
                    unsigned char  fa[MAX_MANTISSA_SIZE + 1] = { 0 };
                    int      i;
                    /* It was a float, lets parse the float and then dump it */
                    if ( c_double_strings ) { 
                        output_double_string_load(value);
                    } else {
                        dofloat(c_maths_mode,value, fa);
                        defbyte();
                        for ( i = 0; i < c_fp_size; i++ ) {
                            if ( i ) outbyte(',');
                            outdec(fa[i]);
                        }
                    }
                } else if (type->kind == KIND_FLOAT16) {
                    unsigned char  fa[MAX_MANTISSA_SIZE + 1] = { 0 };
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
            }
        } else {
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
    load_constant(&lval);
    immedlit(dumplocation,0); nl();
    callrts("dstore");
    gen_switch_section(c_data_section);
}
