 
#include "ccdefs.h"
#include "define.h" 
#include "utlist.h"

static void declfunc(Type *type, enum storage_type storage);
static void handle_kr_type_parameters(Type *func);
static void note_spec_word(const char *w);

Type   *type_void = &(Type){ KIND_VOID, 1, 0, .len=1 };
Type   *type_carry = &(Type){ KIND_CARRY, 1, 0, .len=1 };
Type   *type_char = &(Type){ KIND_CHAR, 1, 0, .len=1 };
Type   *type_uchar = &(Type){ KIND_CHAR, 1, 1, .len=1 };
Type   *type_bool = &(Type){ KIND_CHAR, 1, 1, .len=1, .isbool=1 };
Type   *type_int = &(Type){ KIND_INT, 2, 0, .len=1 };
Type   *type_uint = &(Type){ KIND_INT, 2, 1, .len=1 };
Type   *type_long = &(Type){ KIND_LONG, 4, 0, .len=1 };
Type   *type_ulong = &(Type){ KIND_LONG, 4, 1, .len=1 };
Type   *type_double = &(Type){ KIND_DOUBLE, 6, 0, .len=1 }; 
Type   *type_float16 = &(Type){ KIND_FLOAT16, 2, 0, .len=1 }; 
Type   *type_accum16 = &(Type){ KIND_ACCUM16, 2, 0, .len=1 }; 
Type   *type_uaccum16 = &(Type){ KIND_ACCUM16, 2, 1, .len=1 }; 
Type   *type_accum32 = &(Type){ KIND_ACCUM32, 4, 0, .len=1 }; 
Type   *type_uaccum32 = &(Type){ KIND_ACCUM32, 4, 1, .len=1 }; 
Type   *type_longlong = &(Type){ KIND_LONGLONG, 8, 0, .len=1 }; 
Type   *type_ulonglong = &(Type){ KIND_LONGLONG, 8, 1, .len=1 }; 

static namespace  *namespaces = NULL;

/* One declaration's specifiers. -1 means the caller keeps its default storage. */
typedef struct {
    int storage;
    int32_t ataddress;
    int permit_storage;
    int allow_at;
    int banked;            /* leading __banked: FARACC on the declarator */
    int consumed;          /* a bad statement was diagnosed and skipped */
    int saw_inline;        /* function specifier; not a storage class */
    int saw_auto;          /* auto or register; not a recorded storage class */
    int long_double;       /* long double or double long was the type */
} DeclSpecs;

static void init_specs(DeclSpecs *ds, int permit_storage, int allow_at)
{
    ds->storage = -1;
    ds->ataddress = -1;
    ds->permit_storage = permit_storage;
    ds->allow_at = allow_at;
    ds->banked = 0;
    ds->consumed = 0;
    ds->saw_inline = 0;
    ds->saw_auto = 0;
    ds->long_double = 0;
}

/* A later declarator in the same declaration keeps the specifier. */
static void carry_inline(DeclSpecs *ds, int saw_inline)
{
    init_specs(ds, 0, 0);
    ds->saw_inline = saw_inline;
}

static void reject_inline_on_object(Type *type, DeclSpecs *ds)
{
    if (type == NULL || ds == NULL || ds->saw_inline == 0)
        return;
    if (type->kind == KIND_FUNC)
        return;
    errorfmt("inline is only permitted on a function", 0);
}

static void set_storage(DeclSpecs *ds, enum storage_type storage)
{
    if (ds->permit_storage == 0) {
        errorfmt("Storage class specifier is not permitted here", 0);
        return;
    }
    /* C90 allows one storage class. A repeated class is an error and the
       first one is kept. Older sccz80 accepted `static static`. */
    if (ds->storage >= 0)
        errorfmt("More than one storage class in declaration", 0);
    else
        ds->storage = (int)storage;
}

/* One qualifier or storage-class specifier. Type keywords stay for the caller. */
static int take_qual_or_storage(Type *type, DeclSpecs *ds)
{
    /* const in any position sets isconst. Trailing const
       (`static int const`) is kept, so the object is rodata_compiler
       rather than data_compiler. amatch records the word: a call
       argument is parsed again from those recorded tokens, and swallow
       would drop the qualifier. */
    if (amatch("const")) {
        if (type)
            type->isconst = 1;
        note_spec_word("const");
        return 1;
    }
    if (amatch("volatile")) {
        if (type)
            type->isvolatile = 1;
        note_spec_word("volatile");
        return 1;
    }
    /* C99 function specifier. It may repeat and it is not a storage class.
       Nothing is substituted. A non-static inline is still published, which
       is an external definition even when C99 would keep only an inline
       definition. */
    if (swallow("inline")) {
        ds->saw_inline = 1;
        note_spec_word("inline");
        return 1;
    }
    if (amatch("extern")) {
        set_storage(ds, EXTERNAL);
        note_spec_word("extern");
        return 1;
    }
    if (amatch("static")) {
        set_storage(ds, LSTATIC);
        note_spec_word("static");
        return 1;
    }
    if (amatch("typedef")) {
        set_storage(ds, TYPDEF);
        note_spec_word("typedef");
        return 1;
    }
    return 0;
}

/* Qualifiers and a storage class are consumed before lit is tested.
   A failed match has still consumed those specifiers. */
static int amatch_type(Type *type, DeclSpecs *ds, char *lit)
{
    while (take_qual_or_storage(type, ds))
        ;
    return amatch(lit);
}

/* A type-specifier keyword, as a whole token. longitude and integer
   are names. typeof is a name unless '(' follows, so it is not here. */
static int take_type_specifier_keyword(void)
{
    static char *words[] = {
        "signed", "unsigned", "char", "short", "int", "long",
        "float", "double", "void", "_Bool", "_Accum", "_Float16",
        "struct", "union", "enum",
        NULL
    };
    char **w;

    blanks();
    for (w = words; *w != NULL; w++) {
        if (astreq(line + lptr, *w))
            return amatch(*w);
    }
    return 0;
}

static Type *end_specs(Type *type, DeclSpecs *ds)
{
    if (type != NULL)
        while (take_qual_or_storage(type, ds))
            ;
    /* Qualifiers already belong to the object. A type keyword after
       long double is not the declarator name. */
    if (ds != NULL && ds->long_double && take_type_specifier_keyword()) {
        errorfmt("Type specifier cannot follow long double", 0);
        while (take_type_specifier_keyword())
            ;
    }
    return type;
}



static int parse_namespace(Type *type);

/* C11 6.10.8.3: variable length arrays are optional. A present bound
   that is not an integer constant expression, and [*], are that feature.
   Any type derived from one is variably modified. An omitted bound is not. */
static void reject_vla(void)
{
    errorfmt("variable length arrays and variably modified types are not supported", 1);
}

static int32_t needsub(void)
{
    double  val;
    Kind    valtype;

    if (cmatch(']'))
        return (0); /* null size */
    if (constexpr(&val,&valtype, 0) == 0) {
        reject_vla();
        val = 1;
    } else if (kind_is_floating(valtype)) {
        /* A floating constant is not an integer constant expression. */
        errorfmt("Array bound is not an integer constant expression", 1);
    } else if (val < 0) {
        errorfmt("Negative Size Illegal", 1);
        val = (-val);
    }
    needchar(']'); /* force single dimension */
    return (val); /* and return size */
}




static void parse_bitfield(Type *type)
{
    double val;
    Kind   valtype;
    if (cmatch(':')) {
        if ( !kind_is_integer(type->kind) || type->kind == KIND_LONG ) {
           errorfmt("Cannot define a bitfield on non-integer (or long) type",1);
        } else {
           constexpr(&val, &valtype, 1);
           if ( val > 16 ) {
               errorfmt("Cannot define a bitfield on non-integer type",1);
           } else if (type->isbool && val != 1) {
               errorfmt("A _Bool bit-field must have width 1", 1);
           } else {
               type->bit_size = val;
           }
        }
    }
}

array *array_init(void (*destructor)(void *))
{
    array *arr = CALLOC(1,sizeof(*arr));
    arr->size = 0;
    arr->elems = NULL;
    arr->destructor = destructor;
    return arr;
}

void array_free(array *arr)
{
    int i;
    // TODO: Destruction of contents
    for ( i = 0; i < arr->size; i++ ) {
        if ( arr->destructor ) arr->destructor(arr->elems[i]);
    }
    FREENULL(arr->elems);
    FREENULL(arr);
}

size_t array_len(array *arr)
{
    return arr->size;
}

void array_add(array *arr, void *elem)
{
    size_t   i = arr->size++;
    arr->elems = REALLOC(arr->elems, arr->size * sizeof(arr->elems[i]));
    arr->elems[i] = elem;
}

void *array_get_byindex(array *arr, int index)
{
    if ( index < 0 || index >= arr->size ) {
        return NULL;
    }
    return arr->elems[index];
}

void array_del_byindex(array *arr, int index)
{
    int i;

    if ( index < 0 || index >= arr->size ) {
        return;
    }

    // Destroy element
    if ( arr->destructor ) {
        arr->destructor(arr->elems[index]);
    }

    for ( i = index; i < arr->size - 1; i++ ) {
        arr->elems[i] = arr->elems[i+1];
    }
    arr->size--;
}




static Type *declare_global_declarators(enum storage_type storage, decl_mode mode, Type *type, Type *base_type, int32_t ataddress, int saw_inline);
static Type *parse_type(DeclSpecs *ds);
Type *dodeclare2(Type **base_type, decl_mode mode, DeclSpecs *ds);


static Type *tag_hash = NULL;

/* A tag introduced in a block hides the outer one until the block ends.
   File scope (current_block 0) is not undone. */
struct tag_undo {
    char name[NAMESIZE];
    Type *outer;
    int block;
};

static struct tag_undo *tag_undo;
static int tag_undo_n;
static int tag_undo_max;

/* A parameter list has its own tag scope (C90 6.1.2.1). 0 means none is
   waiting. A definition keeps it until the function ends. The outermost
   body block becomes that scope. A prototype drops it when the declarator
   is not a body.
   The id is negative. scope_block numbers C_LINE blocks, and this list
   must not take one of those numbers. */
static int param_tag_block;
static int param_tag_seq;
static int cast_decl_depth;
static int in_struct_body;

/* One specifier word that implied int, per cast nesting level.
   `(far) + near` is the object when `far` is in scope. `(far) x`
   stays a cast when that name is not an object. `(far int)` is a
   type either way: an explicit type keyword is not this word. */
enum { CAST_OBJ_MAX = 8 };
static char cast_obj_word[CAST_OBJ_MAX][NAMESIZE];
static char cast_obj_locked[CAST_OBJ_MAX];
static char cast_obj_finished[NAMESIZE];
static int *spec_nwords;
static char *spec_oneword;

static void note_spec_word(const char *w)
{
    if (spec_nwords == NULL || w == NULL || w[0] == 0)
        return;
    if (*spec_nwords == 0 && spec_oneword != NULL)
        strcpy(spec_oneword, w);
    (*spec_nwords)++;
}

static void publish_cast_obj(int implied, int nwords, const char *one)
{
    int d = cast_decl_depth;

    if (d <= 0 || d >= CAST_OBJ_MAX || cast_obj_locked[d])
        return;
    cast_obj_locked[d] = 1;
    cast_obj_word[d][0] = 0;
    if (implied && nwords == 1 && one != NULL && one[0] != 0)
        strcpy(cast_obj_word[d], one);
}

/* `struct S;`, `union U;` and `enum E;` name no declarator. That starts
   a tag in this block. A use such as `struct S *p` keeps the visible tag.
   File scope has no inner block to open. */
static int bare_tag_decl(void)
{
    if (current_block == 0)
        return 0;
    blanks();
    return ch() == ';';
}

/* The newest binding of this name was made in the block now open. */
static int tag_bound_here(const char *name)
{
    int i;

    for (i = tag_undo_n - 1; i >= 0; i--) {
        if (strcmp(tag_undo[i].name, name) == 0)
            return tag_undo[i].block == current_block;
    }
    return current_block == 0;
}

/* Install t under its name. outer was the visible tag, or NULL. */
static void shadow_tag(Type *t, Type *outer)
{
    struct tag_undo *u;

    if (outer)
        HASH_DEL(tag_hash, outer);
    HASH_ADD_STR(tag_hash, name, t);
    if (current_block == 0)
        return;
    if (tag_undo_n == tag_undo_max) {
        tag_undo_max = tag_undo_max ? tag_undo_max * 2 : 16;
        tag_undo = REALLOC(tag_undo, tag_undo_max * sizeof(*tag_undo));
    }
    u = &tag_undo[tag_undo_n++];
    strcpy(u->name, t->name);
    u->outer = outer;
    u->block = current_block;
}

void tag_leave_block(int block)
{
    while (tag_undo_n > 0 && tag_undo[tag_undo_n - 1].block == block) {
        struct tag_undo *u = &tag_undo[--tag_undo_n];
        Type *cur = find_tag(u->name);

        if (cur)
            HASH_DEL(tag_hash, cur);
        if (u->outer)
            HASH_ADD_STR(tag_hash, name, u->outer);
    }
}

static void close_param_tag_scope(void)
{
    if (param_tag_block == 0)
        return;
    tag_leave_block(param_tag_block);
    param_tag_block = 0;
}

/* Next parameter-list tag id. Negative, so it is not a C_LINE block. */
static int alloc_param_tag_scope(void)
{
    return --param_tag_seq;
}

/* keep: this list may be the parameter list of a function definition.
   The tags stay visible until close_param_tag_scope(). */
static void finish_param_tag_scope(int keep, int own_scope, int saved_block)
{
    if (keep) {
        param_tag_block = own_scope;
        current_block = saved_block;
        return;
    }
    tag_leave_block(own_scope);
    current_block = saved_block;
}

/* Both keep paths (a typed declarator and a K&R definition) store the
   list here. The list was numbered on its own. The function's outermost
   block is that scope, so a tag defined there is a redefinition and a
   bare forward there names the same tag. A nested block still shadows. */
void adopt_param_tag_scope(int body_block)
{
    int old;
    int i;

    old = param_tag_block;
    if (old == 0 || body_block == 0 || old == body_block)
        return;
    for (i = 0; i < tag_undo_n; i++) {
        if (tag_undo[i].block == old)
            tag_undo[i].block = body_block;
    }
    param_tag_block = body_block;
}

void add_tag(Type *type)
{
    shadow_tag(type, NULL);
}

Type *find_tag(const char *name)
{
    Type *t;
    HASH_FIND_STR(tag_hash, name, t);

    return t;
}

/* The field itself is the tree's type, never a copy. *bias, when bias is
   not NULL, is the extra offset of the anonymous structs wrapped around it.
   The caller's offset is field->offset + *bias. */
Type *find_tag_field(Type *tag, const char *fieldname, int *bias)
{
    size_t    i;

    if (bias)
        *bias = 0;
    if (tag == NULL)
        return NULL;
    for ( i = 0; i < array_len(tag->fields) ; i++ ) {
        Type *field = array_get_byindex(tag->fields, i);

        // Consider anonymous structs
        if ( strlen(field->name) == 0 && field->kind == KIND_STRUCT ) {
            int inner = 0;
            size_t parent = field->offset;

            field = find_tag_field(field->tag, fieldname, &inner);

            if ( field ) {
                if (bias)
                    *bias = (int)parent + inner;
                return field;
            }
            continue;
        }
        if ( strcmp(field->name, fieldname) == 0 ) {
            if (bias)
                *bias = 0;
            return field;
        }
    }
    return NULL;
}

/* A member such as `struct node *next`, parsed while `node` is still open,
   keeps the incomplete size (-1). Completing the tag updates the tag only.
   Publish the real size into the types that already point at it. */
static void publish_one(Type *node, Type *tag, int depth)
{
    size_t i;

    if (node == NULL || node == tag || depth > 64)
        return;
    if (node->kind == KIND_STRUCT && node->tag == tag)
        node->size = tag->size;
    publish_one(node->ptr, tag, depth + 1);
    publish_one(node->return_type, tag, depth + 1);
    if (node->kind == KIND_ARRAY && node->len > 0 && node->ptr &&
        node->ptr->kind == KIND_STRUCT && node->ptr->tag == tag)
        node->size = node->len * tag->size;
    if (node->parameters == NULL)
        return;
    for (i = 0; i < array_len(node->parameters); i++)
        publish_one(array_get_byindex(node->parameters, i), tag, depth + 1);
}

static void publish_struct_size(Type *tag)
{
    Type *t;
    SYMBOL *sym;

    for (t = tag_hash; t != NULL; t = t->hh.next) {
        size_t i;

        if (t->fields == NULL)
            continue;
        for (i = 0; i < array_len(t->fields); i++)
            publish_one(array_get_byindex(t->fields, i), tag, 0);
    }
    for (sym = symtab; sym != NULL; sym = sym->hh.next)
        publish_one(sym->ctype, tag, 0);
    for (sym = STARTLOC; sym < locptr; sym++)
        publish_one(sym->ctype, tag, 0);
}





static Type *parse_decl_tail(Type *base_type, int named_fn);
static Type *parse_decl(char name[], Type *base_type);

void free_type(void *data)
{
    Type *type = data;

    if ( type->fields)
        array_free(type->fields);
    if ( type->parameters )
        array_free(type->parameters);
    if ( type->return_type ) 
        free_type(type->return_type);
    FREENULL(type);
}

Type *make_constant(const char *name, int64_t value)
{
    SYMBOL *ptr;
    Type *type = CALLOC(1,sizeof(*type));

    // TODO: We need to make constants long if necessary
    type->kind = KIND_ENUM;
    type->isconst = 1;
    strcpy(type->name, name);
    type->value = value;

    /* A constant in a block hides an outer constant or local of the
       same name. The block pops it with the other locals. File scope
       stays in the global table. */
    if (ncmp > 0) {
        ptr = addloc(type->name, type, ID_VARIABLE, KIND_ENUM, 0);
        if (ptr && ptr->ctype && ptr->ctype->kind == KIND_ENUM) {
            ptr->ctype = type;
            ptr->type = KIND_ENUM;
            ptr->size = (int)value;
            ptr->isassigned = 1;
        }
        return type;
    }
    ptr = addglb(type->name, type, ID_VARIABLE, KIND_ENUM, 0, STATIK);
    ptr->size = value;
    ptr->isassigned = 1;

    return type;
}

Type *make_enum(const char *name)
{
    Type *type = CALLOC(1,sizeof(*type));

    type->fields = array_init(NULL);    
    type->kind = KIND_INT; /// Erk
    type->size = 2;
    type->len = 1;
    type->isconst = 1;
    strcpy(type->name, name);
    type->enum_tag = debug_enum_key(name);

    return type;
}

Type *make_pointer(Type *base_type)
{
    Type *type = CALLOC(1,sizeof(*type));
    type->kind = base_type->isfar ? KIND_CPTR : KIND_PTR;
    type->ptr = base_type;
    type->size = base_type->isfar ? 3 : 2;
    type->len = 1;
    type->isunsigned = 1;
    return type;
}


Type *make_array(Type *base_type,int32_t len)
{
    Type *type = CALLOC(1,sizeof(*type));
    type->kind = KIND_ARRAY;
    type->ptr = base_type;
    type->flags = base_type->flags;
    type->len = len;
    if ( len > 0 ) {
        /* An incomplete element has size <= 0. Two of those must not
           become defs -2. Size -1 is the dump skip. An unsized array
           (len <= 0) stays on that path and is not diagnosed here. */
        if (base_type->size <= 0) {
            type->size = -1;
            errorfmt("Array element type is incomplete", 0);
            return type;
        }
        /* The product is stored in a signed int. A wrapped size becomes a negative defs. */
        if (len > INT32_MAX / base_type->size) {
            type->size = -1;
            errorfmt("Array size is too large", 1);
            return type;
        }
        type->size = (int)(len * base_type->size);
    } else {
        type->size = -1;
    }
    return type;
}

int ispointer(Type *type)
{
    return type->kind == KIND_PTR || type->kind == KIND_CPTR;
}

/* The tag keeps the underlying integer. A later declarator copies the tag. */
static void apply_enum_underlying(Type *ptr, Type *underlying)
{
    ptr->kind = underlying->kind;
    ptr->size = underlying->size;
    ptr->isunsigned = underlying->isunsigned;
    ptr->isshort = underlying->isshort;
    ptr->isbool = underlying->isbool;
    ptr->explicitly_signed = underlying->explicitly_signed;
}

static int word_is_type_name(char *s);

/* `enum E : unsigned char` names a type. `enum E : 3` and `_Generic`'s
   `enum E : 1` do not. A call argument is copied as it is parsed and then
   parsed again, so a colon that is not a type must stay unconsumed. */
static int colon_starts_underlying(void)
{
    int i, k;
    char word[NAMESIZE];

    if (rcmatch(':') == 0)
        return 0;
    i = lptr + 1;
    while (line[i] == ' ' || line[i] == '\t')
        i++;
    /* End of line stays a bit-field. The width may be on the next line. */
    if (!alpha(line[i]))
        return 0;
    k = 0;
    while (an(line[i]) && k < NAMESIZE - 1)
        word[k++] = line[i++];
    word[k] = 0;
    if (an(line[i]))
        return 0;
    return word_is_type_name(word);
}

static Type *parse_enum(Type *type)
{
    Type *ptr;
    Type *underlying = NULL;
    char sname[NAMESIZE];
    static int num_enums_defined = 0;

    type->kind = KIND_INT;
    type->len = 1;
    type->size = 2;
    type->isunsigned = c_default_unsigned;
    if ( symname(sname) == 0 )
        snprintf(sname, sizeof(sname),"0__anonenum_%d_%d", lineno, num_enums_defined++);

    if ( colon_starts_underlying() ) {
        Type *base;
        DeclSpecs ds;

        cmatch(':');
        init_specs(&ds, 0, 0);
        base = parse_type(&ds);
        if ( base && kind_is_integer(base->kind) && base->kind != KIND_ENUM ) {
            underlying = base;
        } else {
            errorfmt("The underlying type of an enum must be an integer type", 1);
        }
    }

    {
        Type *prev = find_tag(sname);
        int here = prev && tag_bound_here(sname);
        int defining = rcmatch('{');

        /* A tag in this block is the one to complete. A use reuses an
           outer tag. A bare `enum E;` starts a tag in this block. */
        if (prev && here && prev->kind != KIND_STRUCT)
            ptr = prev;
        else if (prev && !defining && prev->kind != KIND_STRUCT && !bare_tag_decl())
            ptr = prev;
        /* A bare `enum E;` in this block hides an outer struct or union.
           gcc -std=c90 rejects that forward enum. sccz80 already accepts
           a bare enum, so the same shape applies here. */
        else if (!defining && prev && prev->kind == KIND_STRUCT && (here || !bare_tag_decl())) {
            errorfmt("Enum tag '%s' is a struct or union tag", 1, sname);
            return type;
        } else if (prev && here && defining) {
            errorfmt("Redefinition of enum '%s'", 1, sname);
            junk();
            return type;
        } else {
            ptr = make_enum(sname);
            if (underlying)
                apply_enum_underlying(ptr, underlying);
            shadow_tag(ptr, prev);
            underlying = NULL;
            if (rcmatch(';'))
                return ptr;
        }
    }
    if ( underlying ) {
        if ( array_len(ptr->fields) == 0 )
            apply_enum_underlying(ptr, underlying);
        else
            errorfmt("Redefinition of the underlying type of enum '%s'", 1, ptr->name);
    }

    if ( array_len(ptr->fields) && rcmatch('{')) {
        errorfmt("Redefinition of enum '%s'", 1, sname);
        junk();
    } else if ( array_len(ptr->fields) == 0 && rcmatch('{')) {
        int32_t  value = 0;        
        needchar('{');
        do {
            Type *elem;

            if (symname(sname) == 0)
                illname(sname);
            if (cmatch('=')) {
                double dval;
                Kind   valtype;

                constexpr(&dval, &valtype, 1);
                if ( kind_is_floating(valtype))
                    warningfmt("unknown","Unexpected floating point encountered, taking int value");
                value = dval;
            }
            elem = make_constant(sname, value);
            array_add(ptr->fields, elem);  // Keep reference to the enum value so we validate switches..            
            value++;
        } while (cmatch(',') && !rcmatch('}'));
        needchar('}');
        debug_write_enum(ptr);
        return ptr;
    } 
    /* The tag's isconst is synthetic. This declaration keeps only the
       qualifier written on it, so plain enum E is not const. */
    {
        char wasconst = type->isconst;
        char wasvolatile = type->isvolatile;

        *type = *ptr;
        type->isconst = wasconst;
        type->isvolatile |= wasvolatile;
    }
    return type;
}

int align_struct(Type *str)
{
    int   i;
    int   bitoffs = 0;  // How much within an int we've consumed
    int   offset = 0;   // Offset from start of struct

    // Go through the members in a struct and align bitfields
    for ( i = 0; i < array_len(str->fields); i++ ) {
        Type *elem = array_get_byindex(str->fields, i);

        if ( elem->bit_size == 0 ) {
            if ( bitoffs ) {
                offset += ((bitoffs - 1)/ 8) + 1;
                bitoffs = 0;
            }
            if ( elem->size != -1 ) {
                elem->offset = offset;
                offset += elem->size;
            }
        } else {
            // It's a bitfield...
            if ( elem->bit_size + bitoffs > 8 &&
                (elem->bit_size + bitoffs) / 8 != (bitoffs / 8) && bitoffs ) {
                offset += ((bitoffs-1) / 8) + 1;
                bitoffs = 0;
            }
            elem->isunsigned = elem->explicitly_signed ? 0 : 1;  // Default unsigned, signed if explicitly so
            elem->offset = offset;
            elem->bit_offset = bitoffs;
            //printf("i=%d: %s %d +%d @%d, %d\n",i,elem->name, elem->isunsigned, elem->offset, elem->bit_offset, elem->bit_size);
            bitoffs += elem->bit_size;
            if  ( strlen(elem->name) == 0) {
                array_del_byindex(str->fields, i);
                i--;
            }
        }
    }
    if ( bitoffs ) {
        offset += ((bitoffs -1) / 8) + 1;
    }
    return offset;
}

Type *parse_struct(Type *type, char isstruct)
{
    char    sname[NAMESIZE];
    Type   *str = NULL;
    size_t  offset = 0;
    int     size = 0;
    static int num_structs;

    if ( symname(sname) ) {
        Type *prev = find_tag(sname);
        int here = prev && tag_bound_here(sname);
        int defining = rcmatch('{');

        if (prev && here && prev->kind == KIND_STRUCT) {
            str = prev;
            if (str->weak == 0) {
                if (defining) {
                    multidef(sname);
                    return NULL;
                }
                type->kind = KIND_STRUCT;
                type->size = str->size;
                type->tag = str;
                type->isstruct = isstruct;
                return type;
            }
            /* A weak tag in this block is completed below. */
        } else if (prev && !defining && prev->kind == KIND_STRUCT) {
            /* A bare forward declaration starts an incomplete tag in
               this block. A use keeps the visible tag. */
            if (bare_tag_decl()) {
                str = CALLOC(1,sizeof(*str));
                str->kind = KIND_STRUCT;
                str->weak = 1;
                str->size = -1;
                str->fields = array_init(free_type);
                str->isstruct = isstruct;
                strcpy(str->name, sname);
                shadow_tag(str, prev);
            } else {
                str = prev;
            }
            type->kind = KIND_STRUCT;
            type->size = str->size;
            type->tag = str;
            type->isstruct = isstruct;
            return type;
        } else if (prev && here && defining) {
            multidef(sname);
            return NULL;
        /* A bare `struct E;` hides an outer enum. A use, or the same
           block, still conflicts. The new weak tag is the else branch. */
        } else if (!defining && prev && (here || !bare_tag_decl())) {
            multidef(sname);
            return NULL;
        } else {
            str = CALLOC(1,sizeof(*str));
            str->kind = KIND_STRUCT;
            str->weak = 1;
            str->size = -1;
            str->fields = array_init(free_type);
            str->isstruct = isstruct;
            strcpy(str->name, sname);
            shadow_tag(str, prev);
        }
    } else {
        // Anonymous struct
        str = CALLOC(1,sizeof(*str));
        snprintf(str->name, sizeof(str->name), "0__anon%s_%d_%d", isstruct ? "struct" : "union", lineno, num_structs++);
        str->kind = KIND_STRUCT;
        str->fields = array_init(free_type); 
        str->weak = 1;
        str->size = -1;
        str->isstruct = isstruct;        
        add_tag(str);        
    } 
    if ( rcmatch('{')) {
        Type *elem;
        Type *base_type = NULL;
        int   saw_inline = 0;
        needchar('{');
        /* A member declarator is not a function definition. */
        in_struct_body++;
        do {
            DeclSpecs field;
            int       cont;

            // Read each field now */
            blanks();
            cont = base_type != NULL;
            carry_inline(&field, cont ? saw_inline : 0);
            elem = dodeclare2(&base_type, MODE_NONE, &field);
            if (cont == 0)
                saw_inline = field.saw_inline;
            
            if ( elem != NULL ) {
                if ( !ispointer(elem) && elem->ptr && elem->ptr->tag && elem->ptr->tag->weak ) {
	           errorfmt("Field '%s' has incomplete type", 1, elem->name);
                }
                if ( strlen(elem->name) == 0 && elem->kind != KIND_STRUCT ) {
                    if ( !rcmatch(':')) {
                        errorfmt("Member variables must be named",1);
                    } else {
                        // It's a padding bitfield
                    }
                }
                elem->offset = offset;
                if ( isstruct ) {
                    // Accept arr[0] as a synonym for arr[] for flexible members
                    if ( elem->size == 0 && elem->kind == KIND_ARRAY ) {
                        elem->size = -1;
                        elem->len = -1;
                    }
                    if ( elem->size != -1 ) {
                        offset += elem->size;
                        size += elem->size;
                    }
                } else { 
                    if ( elem->size > size ) size = elem->size;
                }
                array_add(str->fields, elem);
            } else {
                break;
            }
            // Parse out bitfields
            parse_bitfield(elem);

            // It was a flexible member, this needs to be last in the sturct
            if ( elem->size <= 0 ) {
                if ( rcmatch(';') == 0 ) {
                    errorfmt("Flexible member needs to be last element of struct",1);
                }
                needchar(';');
                if ( rcmatch('}') == 0 ) {
                    errorfmt("Flexible member needs to be last element of struct",1);
                }
                break;
            }

            if ( rcmatch('}')) 
                break;
            if ( cmatch(';')) {
                base_type = NULL;
                saw_inline = 0;
                continue;
            }
            needchar(',');
        } while ( 1 );
        needchar('}');
        in_struct_body--;
        if ( isstruct ) {
            size = align_struct(str);
        }
        str->size = size;  // It's now defined
        str->weak = 0;
        publish_struct_size(str);
        debug_write_type(str);
    }
    // TODO: Only pointers to weak structures are valid
    type->kind = KIND_STRUCT;
    type->tag = str;
    type->size = str->size;
    type->isstruct = str->isstruct;
    return type;
}

static int apply_typedef(Type *type, SYMBOL *ptr)
{
    char wasconst = type->isconst;
    char wasvolatile = type->isvolatile;

    *type = *ptr->ctype;
    type->isconst |= wasconst;
    type->isvolatile |= wasvolatile;
    if ( type->tag && type->size == -1)
        type->size = type->tag->size;
    return 0;
}

/* The next identifier, without consuming it. symname() would echo into
   a copied call argument. */
static int peek_ident(char *sname)
{
    int i = lptr;
    int k = 0;

    if (!alpha(line[i]))
        return 0;
    while (an(line[i]) && k < NAMESIZE - 1)
        sname[k++] = line[i++];
    sname[k] = 0;
    if (an(line[i]))
        return 0;
    return 1;
}

static int chase_typedef(Type *type)
{
    SYMBOL *ptr;
    char sname[NAMESIZE];

    blanks();

    /* The nearest in-scope local of this name hides an outer typedef.
       A block typedef is that local and still matches. */
    if (peek_ident(sname)) {
        for (ptr = locptr - 1; ptr >= STARTLOC; ptr--) {
            if (strcmp(ptr->name, sname) != 0)
                continue;
            if (ptr->storage == TYPDEF && amatch(ptr->name))
                return apply_typedef(type, ptr);
            return -1;
        }
        if (findstc(sname))
            return -1;
    }
    for ( ptr = symtab; ptr != NULL; ptr = ptr->hh.next ) {
        if (ptr->storage == TYPDEF && amatch(ptr->name))
            return apply_typedef(type, ptr);
    }
    return -1;
}

/* A modifier that belongs after the declarator. __banked is also a prefix. */
static void skip_paren_list(void)
{
    int depth;

    blanks();
    if (ch() != '(')
        return;
    gch();
    depth = 1;
    while (depth > 0 && eof == 0) {
        if (ch() == 0) {
            preprocess();
            continue;
        }
        if (ch() == '(')
            depth++;
        else if (ch() == ')')
            depth--;
        gch();
    }
}

static int consume_misplaced_modifier(void)
{
    static char *with_args[] = {
        "__preserves_regs", "__z88dk_params_offset", "__z88dk_hl_call",
        "__z88dk_shortcall_hl", "__z88dk_shortcall",
        NULL
    };
    /* __critical is a statement (stmt.c) and a trailing function
       attribute. Swallowing it here eats a block __critical.
       A leading `__critical` at file scope keeps the missing-token
       diagnostic. That position is not a modifier. */
    static char *plain[] = {
        "__smallc", "__naked", "__stdc", "__nonbanked",
        "__LIB__", "__FASTCALL__", "__CALLEE__", "__SAVEFRAME__",
        "__z88dk_fastcall", "__z88dk_callee", "__z88dk_saveframe",
        "__z88dk_sdccdecl",
        NULL
    };
    char **p;

    for (p = with_args; *p != NULL; p++) {
        if (amatch(*p)) {
            errorfmt("Function modifier %s must follow the declarator", 0, *p);
            skip_paren_list();
            return 1;
        }
    }
    if (amatch("__interrupt")) {
        errorfmt("Function modifier __interrupt must follow the declarator", 0);
        skip_paren_list();
        return 1;
    }
    for (p = plain; *p != NULL; p++) {
        if (amatch(*p)) {
            errorfmt("Function modifier %s must follow the declarator", 0, *p);
            return 1;
        }
    }
    return 0;
}

/* C90 integer specifiers, in any order.
   0: none. 1: only signed or unsigned (a later float, typedef, or _Accum still applies).
   2: char, short, int, or long was seen.
   short and long do not combine. A repeated `int` is accepted as `int int`.
   One long and then double is long double, the same type as double.
   A sign, short, int, char, or a second long leaves double as a name.
   A type specifier after long double is an error, not a name. */
static int parse_int_specs(Type *type, DeclSpecs *ds)
{
    int nsigned = 0, nunsigned = 0, nchar = 0, nshort = 0, nint = 0, nlong = 0;
    int nbool = 0;

    for (;;) {
        if (nbool == 0 && nsigned == 0 && nunsigned == 0 && amatch_type(type, ds, "signed"))
            nsigned = 1;
        else if (nbool == 0 && nsigned == 0 && nunsigned == 0 && amatch_type(type, ds, "unsigned"))
            nunsigned = 1;
        else if (nbool == 0 && nchar == 0 && nshort == 0 && nlong == 0 && nint == 0 &&
                 amatch_type(type, ds, "char"))
            nchar = 1;
        else if (nbool == 0 && nchar == 0 && nshort == 0 && nlong == 0 &&
                 amatch_type(type, ds, "short"))
            nshort = 1;
        else if (nbool == 0 && nchar == 0 && nshort == 0 && nlong < 2 &&
                 amatch_type(type, ds, "long"))
            nlong++;
        else if (nbool == 0 && nchar == 0 && nint == 0 && amatch_type(type, ds, "int"))
            nint = 1;
        else if (nbool == 0 && nchar == 0 && nshort == 0 && nlong == 0 && nint == 1 &&
                 amatch_type(type, ds, "int"))
            nint = 2;
        else if (nbool == 0 && nsigned == 0 && nunsigned == 0 && nchar == 0 &&
                 nshort == 0 && nlong == 0 && nint == 0 &&
                 amatch_type(type, ds, "_Bool"))
            nbool = 1;
        else if (amatch_type(type, ds, "_Bool")) {
            errorfmt("_Bool cannot be combined with other type specifiers", 1);
            nbool = 1;
        } else
            break;
    }
    /* A following type word was not consumed: `_Bool int`, `long _Bool`. */
    if (nbool && (amatch("signed") || amatch("unsigned") || amatch("char") ||
                  amatch("short") || amatch("int") || amatch("long") ||
                  amatch("_Accum") || amatch("float") || amatch("double") ||
                  amatch("_Float16") || amatch("void")))
        errorfmt("_Bool cannot be combined with other type specifiers", 1);
    if (nsigned + nunsigned + nchar + nshort + nint + nlong + nbool == 0)
        return 0;

    if (nsigned) {
        type->isunsigned = 0;
        type->explicitly_signed = 1;
    }
    if (nunsigned)
        type->isunsigned = 1;

    /* The _Accum forms are int/short _Accum, or one long then _Accum. */
    if (nchar == 0 && nlong == 1 && nint == 0 && nshort == 0 &&
        amatch_type(type, ds, "_Accum")) {
        type->kind = KIND_ACCUM32;
        type->size = 4;
    } else if (nchar == 0 && nlong == 0 &&
               ((nint == 1 && nshort == 0) || (nshort == 1 && nint == 0)) &&
               amatch_type(type, ds, "_Accum")) {
        type->kind = KIND_ACCUM16;
        type->size = 2;
    } else if (nbool) {
        type->kind = KIND_CHAR;
        type->size = 1;
        type->isunsigned = 1;
        type->isbool = 1;
    } else if (nchar) {
        type->kind = KIND_CHAR;
        type->size = 1;
        if (type->explicitly_signed == 0 && c_default_unsigned)
            type->isunsigned = 1;
    } else if (nlong == 1 && nsigned == 0 && nunsigned == 0 && nchar == 0 &&
               nshort == 0 && nint == 0 && nbool == 0 &&
               amatch_type(type, ds, "double")) {
        /* C90 long double. Same size and precision as double. */
        type->kind = KIND_DOUBLE;
        type->size = c_fp_size;
        ds->long_double = 1;
    } else if (nlong >= 2) {
        type->kind = KIND_LONGLONG;
        type->size = 8;
    } else if (nlong == 1) {
        type->kind = KIND_LONG;
        type->size = 4;
    } else {
        type->kind = KIND_INT;
        type->size = 2;
    }
    /* short stays KIND_INT. _Generic still tells it from int. */
    if (nshort && nlong == 0)
        type->isshort = 1;
    if (nchar || nshort || nint || nlong || nbool)
        return 2;
    return 1;
}

/* typeof(type-name) or typeof(expression). The expression is not evaluated.
   A copy is returned so a later qualifier does not change the operand.
   A bad operand is diagnosed and left so the declarator can still be read. */
static Type *parse_typeof_operand(void)
{
    Type *of;
    char *before, *start;
    LVALUE ev = {0};
    int savesp = Zsp;
    char got;

    blanks();
    if (!cmatch('(')) {
        got = line[lptr];
        errorfmt("Missing token, expecting ( got %c", 0,
                 (got >= 32 && got < 127) ? got : '?');
        return type_int;
    }
    /* An empty operand is not a type and not an expression. Do not ask
       heir1: ')' is an invalid expression and it would swallow the ')'. */
    if (rcmatch(')')) {
        errorfmt("typeof needs a type or an expression", 0);
        needchar(')');
        return type_int;
    }
    /* `(far + near)` is a sum. An abstract type-name is closed by `)`. */
    if ((of = parse_abstract_type(')')) == NULL) {
        setstage(&before, &start);
        heir1(&ev);
        clearstage(before, 0);
        Zsp = savesp;
        of = ev.ltype;
        if (of == NULL) {
            errorfmt("typeof needs a type or an expression", 0);
            of = type_int;
        } else if (of->kind == KIND_CARRY
            || ev.binop == zeq || ev.binop == zne || ev.binop == zlt
            || ev.binop == zgt || ev.binop == zle || ev.binop == zge)
            of = type_int;
    }
    blanks();
    if (cmatch(')'))
        return of;
    got = line[lptr];
    errorfmt("Missing token, expecting ) got %c", 0,
             (got >= 32 && got < 127) ? got : '?');
    /* Drop the rest of the operand. Stop before ';' so the declaration ends. */
    while (ch() != 0 && ch() != ')' && ch() != ';')
        gch();
    cmatch(')');
    return of;
}

/* typeof is a type specifier when '(' follows on this line. The word is
   otherwise a C99 identifier: a variable, a typedef, or a sizeof operand.
   End of line stays an identifier. blanks() would read the next line, and
   that read is not reversible. */
static int take_typeof_spec(void)
{
    int k;
    int p;
    char *word;

    blanks();
    if ((k = astreq(line + lptr, "typeof")))
        word = "typeof";
    else if ((k = astreq(line + lptr, "__typeof__")))
        word = "__typeof__";
    else
        return 0;
    p = lptr + k;
    while (line[p] == ' ' || line[p] == '\t')
        p++;
    if (line[p] != '(')
        return 0;
    return amatch(word);
}

/* C90 omits the type only when some other declaration-specifier was
   written. A bare name is an expression, not `int`. */
static int specs_imply_int(Type *type, DeclSpecs *ds)
{
    if (ds->storage >= 0 || ds->saw_inline || ds->saw_auto || ds->banked
        || ds->ataddress >= 0)
        return 1;
    if (type->isconst || type->isvolatile || type->namespace != NULL
        || type->isfar)
        return 1;
    return 0;
}

/* Read declaration-specifiers once. Storage, qualifiers, and the integer
   type-specifiers may sit in any C90 order. */
static Type *parse_type(DeclSpecs *ds)
{
    Type *type = CALLOC(1,sizeof(*type));
    int   typed = 0;
    int   nwords = 0;
    int   implied = 0;
    char  one[NAMESIZE];
    int  *saved_n = spec_nwords;
    char *saved_one = spec_oneword;
    Type *result = NULL;

    one[0] = 0;
    spec_nwords = &nwords;
    spec_oneword = one;


    type->len = 1;

    /* One prefix, in any order, and only before the type keyword:
       storage, qualifiers, an address space, __banked, and __at.
       auto and register stay here. After the type word they are names
       (examples/rcmx000/iolib.c, include/arch/abc800.h). */
    for (;;) {
        if (take_qual_or_storage(type, ds))
            continue;
        /* Hints only. The local is still an ordinary stack slot. */
        if (swallow("auto")) {
            ds->saw_auto = 1;
            note_spec_word("auto");
            continue;
        }
        if (swallow("register")) {
            ds->saw_auto = 1;
            note_spec_word("register");
            continue;
        }
        if (parse_namespace(type))
            continue;
        if (ds->banked == 0 && amatch("__banked")) {
            ds->banked = 1;
            note_spec_word("__banked");
            continue;
        }
        if (ds->allow_at && ds->ataddress < 0 && amatch("__at")) {
            Kind valtype;
            double val;

            needchar('(');
            constexpr(&val, &valtype, 1);
            needchar(')');
            ds->ataddress = val;
            continue;
        }
        if (consume_misplaced_modifier())
            continue;
        break;
    }

    if (amatch_type(type, ds, "__sfr")) {
        blanks();
        type->kind = KIND_PORT8;

        if ( amatch_type(type, ds, "__banked")) {
            type->kind = KIND_PORT16;
        }
        match("__at");
        result = end_specs(type, ds);
        goto spec_out;
    }

    if (amatch_type(type, ds, "far")) {
        type->isfar = 1;
        note_spec_word("far");
    } else if ( amatch_type(type, ds, "near")) {
        type->isfar = 0;
        note_spec_word("near");
    }

    /* 2 = char/short/int/long/_Bool already stored. 1 = a sign word; the old
       type chain still runs. 0 = no integer specifier. */
    typed = parse_int_specs(type, ds);
    if ( typed < 2 ) {
        if ( amatch_type(type, ds, "float")) {
            type->kind = KIND_DOUBLE;
            type->size = c_fp_size;
        } else if ( amatch_type(type, ds, "double")) {
            type->kind = KIND_DOUBLE;
            type->size = c_fp_size;
            /* double long is long double. One long only, and only when
               no integer specifier was already seen. A sign or int
               before double leaves a following long as a name. */
            if (typed == 0 && amatch_type(type, ds, "long"))
                ds->long_double = 1;
        } else if ( amatch_type(type, ds, "_Float16")) {
            type->kind = KIND_FLOAT16;
            type->size = 2;
        } else if ( amatch_type(type, ds, "_Accum")) {
            type->kind = KIND_ACCUM16;
            type->size = 2;
        } else if ( amatch_type(type, ds, "void")) {
            type->kind = KIND_VOID;
            type->size = 1;
        } else if ( amatch_type(type, ds, "...")) {
            type->kind = KIND_ELLIPSES;
        } else if ( amatch_type(type, ds, "enum")) {
            Type *en = parse_enum(type);

            if ( en == NULL ) {
                FREENULL(type);
                result = NULL;
                goto spec_out;
            }
            /* A definition returns the shared tag. Its isconst is synthetic.
               This declaration keeps only the qualifier written on it. */
            if ( en != type ) {
                char wasconst = type->isconst;
                char wasvolatile = type->isvolatile;

                *type = *en;
                type->isconst = wasconst;
                type->isvolatile |= wasvolatile;
            }
            result = end_specs(type, ds);
            goto spec_out;
        } else if ( amatch_type(type, ds, "struct")) {
            result = end_specs(parse_struct(type, 1), ds);
            goto spec_out;
        } else if ( amatch_type(type, ds, "union")) {
            result = end_specs(parse_struct(type, 0), ds);
            goto spec_out;
        } else if ( typed == 0 && take_typeof_spec() ) {
            /* A sign or a length word was not already read. unsigned typeof
               stays a syntax error, not a quiet typeof. */
            char wasconst = type->isconst;
            char wasvolatile = type->isvolatile;
            char wasfar = type->isfar;
            Type *of = parse_typeof_operand();

            *type = *of;
            type->name[0] = 0;
            type->isconst |= wasconst;
            type->isvolatile |= wasvolatile;
            type->isfar |= wasfar;
            result = end_specs(type, ds);
            goto spec_out;
        } else if ( chase_typedef(type) < 0 && typed == 0 ) {
            /* Keep the qualifiers already stored on type. */
            if (specs_imply_int(type, ds) == 0) {
                FREENULL(type);
                result = NULL;
                goto spec_out;
            }
            type->kind = KIND_INT;
            type->size = 2;
            /* Trailing const is counted by end_specs. Two words are a
               type (`far const`), not the object named far. */
            implied = 1;
        }
    }

    result = end_specs(type, ds);
spec_out:
    if (result != NULL)
        publish_cast_obj(implied, nwords, one);
    spec_nwords = saved_n;
    spec_oneword = saved_one;
    return result;
}

/* Default is __smallc unless -set-r2l-by-default. */
static void apply_default_convention(Type *type)
{
    if ( c_use_r2l_calling_convention == NO )
        type->flags |= SMALLC;
}

/* main is __stdc: not __smallc, callee, or fastcall. */
static void force_main_stdc(Type *type)
{
    if (strcmp(type->name, "main") == 0 && type->kind == KIND_FUNC)
        type->flags &= ~(SMALLC|CALLEE|FASTCALL);
}

static void parse_trailing_modifiers(Type *type)
{
    apply_default_convention(type);
    char shortcall_hl = 0;
    while (1) {
        if (amatch("__z88dk_fastcall") || amatch("__FASTCALL__")) {
            type->funcattrs.explicit_conv = 1;
            if( type->parameters && array_len(type->parameters) != 1 ) {
                warningfmt("sdcc-compat", "SDCC only supports a single parameter for __z88dk_fastcall\n");
            }
            if( type->parameters && array_len(type->parameters) && 
               ((Type *)array_get_byindex(type->parameters, array_len(type->parameters) - 1))->kind == KIND_STRUCT ) {
                errorfmt("__z88dk_fastcall doesn't support struct as only parameter\n",1);
                continue;
            }
            type->flags |= FASTCALL;
        } else if (amatch("__z88dk_callee") || amatch("__CALLEE__")) {
            type->funcattrs.explicit_conv = 1;
            type->flags |= CALLEE;
        } else if (amatch("__z88dk_saveframe") || amatch("__SAVEFRAME__")) {
            type->flags |= SAVEFRAME;
        } else if (amatch("__smallc")) {
            type->funcattrs.explicit_conv = 1;
            type->flags |= SMALLC;
        } else if (amatch("__stdc")) {
            type->funcattrs.explicit_conv = 1;
            type->flags &= ~SMALLC;
        } else if (amatch("__naked")) {
            type->flags |= NAKED;
            continue;
        } else if ( amatch("__critical")) {
            type->flags |= CRITICAL;
            continue;
        } else if ( amatch("__interrupt")) {
            type->flags |= INTERRUPT;
            type->funcattrs.interrupt = -1;  // Not set
            if ( cmatch('(')) {
                double intval;
                Kind valtype;
                if (constexpr(&intval, &valtype, 0) == 0 ) {
                    errorfmt("Expecting an interrupt parameter",1);
                } else {
                    type->funcattrs.interrupt = intval;
                    needchar(')');
                }
            }
        } else if ( amatch("__banked")) {
            type->flags |= BANKED;
            if (c_banked_style == BANKED_STYLE_TICALC)
                type->funcattrs.params_offset = 4;
        } else if ( amatch("__z88dk_hl_call")) {
            double module, addr;
            Kind  valtype;

            needchar('(');
            if (constexpr(&module, &valtype, 0) == 0 ) {
                errorfmt("Expecting a module address",1);
            } else {
                if ( module < 0 || module > 65535 ) {
                    errorfmt("Module address value is out of range (%x)",1, (int)module);
                }
                needchar(',');
                if ( constexpr(&addr,&valtype,0) == 0 ) {
                    errorfmt("Expecting a call address",1);
                } else {
                    if ( addr < 0 || addr > 65535 ) {
                        errorfmt("Short call value is out of range (%x)",1, (int)addr);
                    }
                    type->flags |= HL_CALL;
                    type->funcattrs.hlcall_module = module;
                    type->funcattrs.hlcall_addr = addr;
                }
            }
            needchar(')');

        } else if ( amatch("__nonbanked")) {
            type->flags &= ~BANKED;
            type->flags |= NONBANKED;
        } else if ( amatch("__z88dk_sdccdecl")) {
            type->funcattrs.explicit_conv = 1;
            type->flags |= SDCCDECL;
            type->flags &= ~SMALLC;
            continue;
        } else if ( amatch("__z88dk_params_offset")) {
            needchar('(');
            double   val;
            Kind     valtype;

            if (constexpr(&val,&valtype, 0) == 0 ) {
                errorfmt("Expecting a constant expression for __z88dk_params_offset", 1);
                val = 0;
            }
            type->funcattrs.params_offset = val;
            needchar(')');
        } else if ( amatch("__z88dk_shortcall") || (shortcall_hl = amatch("__z88dk_shortcall_hl"))) { // __z88dk_shortcall(rstnumber, value)
            uint32_t hl = shortcall_hl ? SHORTCALL_HL : 0;
            double   rstnumber,val;
            Kind  valtype;

            needchar('(');
            if (constexpr(&rstnumber,&valtype, 0) == 0 ) {
                errorfmt("Expecting a restart number",1);
            } else {
                if ( rstnumber < 0 || rstnumber > 0x38 || ((int)rstnumber % 8 ) ) {
                    errorfmt("Invalid rst number: %d",1, (int)rstnumber);
                } 
                needchar(',');
                if (  constexpr(&val,&valtype,0) == 0 ) {
                    errorfmt("Expecting a constant call number",1);
                } else {
                    if ( val < 0 || val > 65535 ) {
                        errorfmt("Short call value is out of range (%x)",1, (int)val);
                    }
                    type->flags |= SHORTCALL | hl;
                    type->funcattrs.shortcall_rst = rstnumber;
                    type->funcattrs.shortcall_value = val;
                }
            }
            needchar(')');
        } else if (amatch("__preserves_regs")) {
            int c;
            needchar('(');
            /* Consume what's inside, isalpha, comma, white space */
            while ((c = ch())) {
                if (isalpha(c) || isspace(c) || c == ',') {
                    gch();
                    continue;
                }
                break;
            }

            needchar(')');
        } else {
            break;
        }
    }

    if ( (type->flags & (NAKED|CRITICAL) ) == (NAKED|CRITICAL) ) {
        errorfmt("Function '%s' is both __naked and __critical, this is not permitted", 1, type->name);
    }
}

static int check_existing_parameter(Type *func, Type *param)
{
    int    i;

    for ( i = 0; i < array_len(func->parameters); i++ ) {
        Type *existing = array_get_byindex(func->parameters,i);

        if ( strlen(param->name) && strcmp(existing->name, param->name) == 0 ) {
            errorfmt("A parameter named %s (argument %d) has already been defined for function",1,  param->name, i+1);
            junk();
            return -1;
        }
    }
    return 0;
}

/* Each parameter list is its own level, so an inner name can shadow an
   outer parameter. The entries are dropped at the end of the declarator. */
static int param_scope_depth;

static void remember_parameter(Type *param)
{
    SYMBOL *sym;
    int saved;

    if (param->name[0] == '\0' || param->kind == KIND_ELLIPSES)
        return;
    saved = ncmp;
    ncmp = saved + param_scope_depth;
    sym = addloc(param->name, param, ID_VARIABLE, param->kind, 0);
    ncmp = saved;
    if (sym)
        sym->isassigned = 1;
}
/* Non-zero while the declarator is a parameter. Nested arrays, and the
   brackets after (*a), see zero. A parameter list inside those brackets
   raises it again. */
static int param_array_depth;

static int take_bracket_qual(int *isconst, int *isvolatile, int *saw_static, int *saw_qual)
{
    if (amatch("static")) {
        if (*saw_static)
            errorfmt("Repeated static in an array bound", 0);
        *saw_static = 1;
        *saw_qual = 1;
        return 1;
    }
    if (amatch("const")) {
        *isconst = 1;
        *saw_qual = 1;
        return 1;
    }
    if (amatch("volatile")) {
        *isvolatile = 1;
        *saw_qual = 1;
        return 1;
    }
    /* No alias analysis. Same as restrict after *. */
    if (swallow("restrict")) {
        *saw_qual = 1;
        return 1;
    }
    return 0;
}

/* [*] is the whole bound. A star that is not followed by ] is an expression. */
static int array_star_bound(void)
{
    int i;

    blanks();
    if (ch() != '*')
        return 0;
    i = lptr + 1;
    while (line[i] == ' ' || line[i] == '\t')
        i++;
    return line[i] == ']' || line[i] == 0;
}

/* An array parameter adjusts to a pointer. Bracket const and volatile
   move onto that pointer. A static bound is dropped with the array:
   sccz80 does not warn and does not change code for it. */
static Type *decay_array_parameter(Type *param)
{
    Type *ptr;

    if (param == NULL || param->kind != KIND_ARRAY)
        return param;
    ptr = make_pointer(param->ptr);
    ptr->namespace = param->namespace;
    ptr->isconst = param->isconst;
    ptr->isvolatile = param->isvolatile;
    strcpy(ptr->name, param->name);
    return ptr;
}

/* A parameter declared as a function adjusts to a pointer to that
   function (C90 6.7.1). The name and the qualifiers stay on the
   pointer. make_pointer leaves the name empty, and an empty name is
   then invented as an unnamed parameter. */
static Type *decay_function_parameter(Type *param)
{
    Type *ptr;

    if (param == NULL || param->kind != KIND_FUNC)
        return param;
    ptr = make_pointer(param);
    ptr->namespace = param->namespace;
    ptr->isconst = param->isconst;
    ptr->isvolatile = param->isvolatile;
    strcpy(ptr->name, param->name);
    return ptr;
}

Type *parse_parameter_list(Type *return_type, int named_fn)
{
    Type *func;
    Type *param;
    int   iskr = 0;
    SYMBOL *scope_mark = locptr;
    int   saved_block;
    int   own_scope;
    int   keep;

    needchar('(');
    param_scope_depth++;
    /* The direct parameter list of a named file-scope declarator may be
       a definition. Every other list ends with this declarator.
       The tag id is not a C_LINE block number. */
    saved_block = current_block;
    own_scope = alloc_param_tag_scope();
    keep = named_fn && param_scope_depth == 1
        && ncmp == 0 && infunc == 0 && cast_decl_depth == 0 && in_struct_body == 0;
    if (keep && param_tag_block)
        close_param_tag_scope();
    current_block = own_scope;

    if ( rcmatch(')') ) {
        cmatch(')');
        func = CALLOC(1,sizeof(*func));
        func->kind = KIND_FUNC;
        func->size = 0;
        func->len = 1;
        func->funcattrs.oldstyle = 1;  // i.e. arbitrary number of parameters
        func->return_type = return_type;
        func->parameters = array_init(free_type);
        parse_trailing_modifiers(func);
        finish_param_tag_scope(keep, own_scope, saved_block);
        param_scope_depth--;
        return func;
    }

    func = CALLOC(1,sizeof(*func));
    func->kind = KIND_FUNC;
    func->size = 0;
    func->len = 1;        
    func->return_type = return_type;
    func->parameters = array_init(NULL);        
    
    do {
        param_array_depth++;
        param = dodeclare2(NULL, MODE_NONE, NULL); // STORAGE_AUTO);
        param_array_depth--;

        if ( param == NULL ) {
            // KR Fake an argument
            iskr = 1;            
            param = CALLOC(1,sizeof(*param));
            *param = *type_int;  // Implicitly int
            if ( symname(param->name) == 0 ) {
                errorfmt("Illegal Argument Name: %s", 0, param->name);
                junk();
            }
        }
        
        // A void type by itself, no parameters
        if ( param->kind == KIND_VOID ) {
            break;
        }
        /* An array parameter becomes a pointer. A function parameter
           becomes a pointer to that function. */
        param = decay_function_parameter(decay_array_parameter(param));
        if ( param->kind == KIND_ELLIPSES) {
            if ( array_len(func->parameters)  ) {
                array_add(func->parameters, param);    
                func->funcattrs.hasva = 1;            
            } else {                    
                errorfmt("Ellipses must follow a parameter",1);
            }
            break;
        } else if ( param->kind == KIND_VOID ) {
            // Break out for a void parameter
            break;
        }
        // It's a parameter that should have a name, if we didn't get one, then fake one.
        // The caller will check if it needs to have a name i.e. we're in function definition context
        // Function pointers set their name inside the call
        if ( strlen(param->name) == 0  && symname(param->name) == 0 ) {
            snprintf(param->name, sizeof(param->name),"0__parameter_%d",(int)array_len(func->parameters));
            param->name[0] = 0;
        }
        if ( check_existing_parameter(func, param) == 0 ) {
            array_add(func->parameters, param);
            /* Later parameters see this name. Popped with scope_mark. */
            remember_parameter(param);
        }

        if ( !rcmatch(','))  {
            if ( iskr && !rcmatch(')'))  {
                // It's just a random character, so maybe it's not a K&R definition
                errorfmt("Cannot parse function argument '%s' - unknown type, but not K&R syntax",1,param->name);
            }
            break;
        }
        needchar(',');
    } while (1);
    needchar(')'); 
    parse_trailing_modifiers(func);

    if ( iskr ) {
        handle_kr_type_parameters(func);
    }

    locptr = scope_mark;
    finish_param_tag_scope(keep, own_scope, saved_block);
    param_scope_depth--;
    return func;
}

Type *parse_decl_array(Type *base_type)
{
    Type *t;
    int32_t   len;
    int       isconst = 0, isvolatile = 0, saw_static = 0, saw_qual = 0;
    int       outermost;
    int       saved;

    needchar('[');
    /* C99: static and the cvr-qualifiers, in either order.
       Only the outermost array of a parameter may carry them. */
    while (take_bracket_qual(&isconst, &isvolatile, &saw_static, &saw_qual))
        ;
    outermost = param_array_depth > 0;
    if (saw_qual && !outermost)
        errorfmt("static or a type qualifier in [] is only permitted on the outermost array of a parameter", 0);

    if (array_star_bound()) {
        reject_vla();
        needchar('*');
        needchar(']');
        len = -1;
    } else if (rcmatch(']')) {
        if (saw_static)
            errorfmt("static in an array bound requires a constant size", 0);
        len = -1;
        needchar(']');
    } else {
        len = needsub(); // Swallows the ]
    }

    /* A further [] is the element, not the outermost array. */
    saved = param_array_depth;
    param_array_depth = 0;
    t = parse_decl_tail(base_type, 0);
    param_array_depth = saved;
    if ( t->kind == KIND_ARRAY && t->len == -1 && len == -1 ) {
        UT_string *str;
                
        utstring_new(str);
        utstring_printf(str,"Must specify array dimension of type: ");
        type_describe(t,str);
        errorfmt("%s", 1, utstring_body(str));
        utstring_free(str);
    }
    t = make_array(t,len);
    if (outermost) {
        t->isconst = isconst;
        t->isvolatile = isvolatile;
    }
    return t;
}

Type *parse_decl_func(Type *base_type, int named_fn)
{
    if ( base_type->kind == KIND_FUNC ) {
        errorfmt("Can't define a function returning a function",1);
        return NULL;
    }
    if ( base_type->kind == KIND_ARRAY ) {
        errorfmt("Can't define a function returning an array",1);
        return NULL;
    }
    if ( base_type->kind == KIND_STRUCT ) {
        Type *ptr = make_pointer(base_type);
        warningfmt("conversion","Can't define a function returning an struct, converting to a pointer");
        strcpy(ptr->name, base_type->name);
        base_type = ptr;
    }


    return parse_parameter_list(base_type, named_fn);
}


Type *parse_decl_tail(Type *base_type, int named_fn)
{    
    if ( rcmatch('['))
        return parse_decl_array(base_type);
    if ( rcmatch('('))
        return parse_decl_func(base_type, named_fn);
    return base_type;
}

static int word_is_type_name(char *s)
{
    static const char *words[] = {
        "int", "char", "short", "long", "signed", "unsigned", "void",
        "float", "double", "struct", "union", "enum", "const", "volatile",
        "restrict", "inline", "extern", "static", "typedef", "register",
        "auto", "_Bool", "_Float16", "_Accum", "__far", "__banked", "__sfr",
        "__at", NULL
    };
    SYMBOL *sym;
    int i;

    for (i = 0; words[i] != NULL; i++) {
        if (strcmp(s, words[i]) == 0)
            return 1;
    }
    sym = findloc(s);
    if (sym == NULL)
        sym = findglb(s);
    return sym != NULL && sym->storage == TYPDEF;
}

/* (name) is the declarator. (int) stays an abstract function declarator. */
static int paren_names_declarator(void)
{
    int i, k;
    char word[NAMESIZE];

    blanks();
    if (ch() != '(')
        return 0;
    i = lptr + 1;
    while (line[i] == ' ' || line[i] == '\t')
        i++;
    if (!alpha(line[i]))
        return 0;
    k = 0;
    while (an(line[i]) && k < NAMESIZE - 1)
        word[k++] = line[i++];
    word[k] = 0;
    if (an(line[i]))
        return 0;
    return !word_is_type_name(word);
}

Type *parse_decl(char name[], Type *base_type)
{
    if (paren_names_declarator()) {
        needchar('(');
        if (symname(name) == 0)
            illname(name);
        needchar(')');
        return parse_decl_tail(base_type, 1);
    }

    if ( rcmatch('(') ) {
        needchar('(');
        if ( rcmatch('*') == 0 ) { // Function parameters
            /* Check for argument list */
            Type *function_type = parse_decl_func(base_type, 0);
            if ( function_type != NULL ) 
                return function_type;
        } else {
            /* It's a function pointer TODO: name etc */
            Type *stub = CALLOC(1,sizeof(*stub));
            Type *t = parse_decl(name, stub);
            Type *tail;
            int   saved_param_array;

            needchar(')');
            /* Brackets here qualify the pointee: (*a)[3] is a pointer
               to an array. A parameter list in the tail raises the depth. */
            saved_param_array = param_array_depth;
            param_array_depth = 0;
            tail = parse_decl_tail(base_type, 0);
            param_array_depth = saved_param_array;
            *stub = *tail;
            FREENULL(tail);
            return t;
        }
    }

    if ( ispointer(base_type) ) {
        /* Qualifiers after * belong to the pointer, in either order.
           amatch keeps the word: a call argument is parsed again. */
        for (;;) {
            if (amatch("const"))
                base_type->isconst = 1;
            else if (amatch("volatile"))
                base_type->isvolatile = 1;
            else if (swallow("restrict"))
                ;
            else
                break;
        }
    }

    if ( rcmatch('*')) {
        Type *ptr;
        needchar('*');
        if ( base_type == NULL ) {
            errorfmt("Pointer to what exactly?",1);
            junk();
            return NULL;
        }
        swallow("restrict");
        if ( amatch("__far"))
            base_type->isfar = 1;
        ptr = make_pointer(base_type);
        parse_namespace(ptr);
        return parse_decl(name, ptr);
    }

    if ( symname(name) ) {
        // TODO, if we're casting then we shouldn't have a name
        return parse_decl_tail(base_type, 1);
    }

    return parse_decl_tail(base_type, 0);
}

/** \brief Parse an expression as used for a cast or a sizeof operation
 */
Type *parse_expr_type(void)
{
    Type *type;
    int d;

    cast_decl_depth++;
    d = cast_decl_depth;
    if (d > 0 && d < CAST_OBJ_MAX) {
        cast_obj_word[d][0] = 0;
        cast_obj_locked[d] = 0;
    }
    type = dodeclare2(NULL, MODE_CAST, NULL);
    if (d > 0 && d < CAST_OBJ_MAX)
        strcpy(cast_obj_finished, cast_obj_word[d]);
    else
        cast_obj_finished[0] = 0;
    cast_decl_depth--;

    /* A declarator name is left on the type. parse_abstract_type rejects
       it: `(far * near)` is a product, not a cast of a named declarator. */
    return type;
}

/* 1 when the type just parsed was implied from one specifier word and
   that word names an object, enumerator, or function in scope.
   A typedef is a type-name. The caller rejects the cast. */
int cast_spec_is_object(void)
{
    char name[NAMESIZE];
    SYMBOL *sym;

    if (cast_obj_finished[0] == 0)
        return 0;
    strcpy(name, cast_obj_finished);
    sym = findloc(name);
    if (sym == NULL)
        sym = findstc(name);
    if (sym == NULL)
        sym = findglb(name);
    if (sym == NULL)
        return 0;
    if (sym->storage == TYPDEF)
        return 0;
    if (sym->ident == ID_MACRO || sym->ident == ID_GOTOLABEL)
        return 0;
    return 1;
}

/* A speculative type-name. The type is returned only when it has no
   declarator name and `closer` is the next token. That token stays.
   `(far + near)` and `(far * near)` restore the cursor and return NULL.
   A lone specifier word that names an in-scope object is that object:
   `(far) + near` is a sum, `(far) x` is a cast only when `far` is not.
   A call copies each token and parses the copy. This look-ahead must
   not copy until the type-name is kept, or the copy contains it twice.
   The line is saved with the column. A controlling expression that
   starts on the next line, or a name split before its operator, is
   put back on the line where the look-ahead started.
   Diagnostics belong to the expression parse that follows a rejection. */
Type *parse_abstract_type(int closer)
{
    int save_fps = buffer_fps_num;
    int save_errs;
    int bad;
    Type *type;

    buffer_fps_num = 0;
    save_errs = spec_errs;
    spec_quiet++;
    line_spec_begin();
    type = parse_expr_type();
    bad = spec_errs != save_errs;
    spec_quiet--;
    if (type != NULL && bad == 0 && cast_spec_is_object() == 0
        && type->name[0] == 0 && rcmatch((char)closer)) {
        buffer_fps_num = save_fps;
        line_spec_copy();
        line_spec_accept();
        return type;
    }
    /* An explicit type that failed (a variable-length array, a bad
       bound) is not an expression. Report that failure. A specifier
       word that names an object stays an expression: `(far(1))`. */
    if (bad && type != NULL && cast_spec_is_object() == 0) {
        buffer_fps_num = save_fps;
        line_spec_reject();
        parse_expr_type();
        return NULL;
    }
    buffer_fps_num = save_fps;
    line_spec_reject();
    return NULL;
}

void diagnose_incomplete_array_cast(Type *type)
{
    /* '{' starts a compound literal, not a cast operand. */
    if (type && type->kind == KIND_ARRAY && type->len == -1 && !rcmatch('{'))
        errorfmt("Cast to incomplete array type", 0);
}

/** \brief Declare a local variableif we need to
 */
int declare_local(int local_static, int permit_storage)
{
    Type *type;
    Type *base_type = NULL;
    SYMBOL *sym;
    DeclSpecs ds;
    int first = 1;

    init_specs(&ds, permit_storage, 0);

    do {
        if ( first )
            type = dodeclare2(&base_type, MODE_NONE, &ds);
        else {
            DeclSpecs cont;

            carry_inline(&cont, ds.saw_inline);
            type = dodeclare2(&base_type, MODE_NONE, &cont);
        }
        if ( type == NULL ) {
            /* T = 1; was diagnosed. The ';' is already consumed. */
            if ( ds.consumed )
                return 1;
            return 0;
        }
        if ( type->name[0] == 0 &&
             (type->kind == KIND_STRUCT || type->enum_tag != NULL) ) {
            /* A tag declaration names no object. Do not keep an empty symbol,
               or a later tag declaration in this block collides with it. */
            needchar(';');
            return 1;
        }
        if ( first ) {
            first = 0;
            if ( ds.storage == (int)EXTERNAL ) {
                declare_global_declarators(EXTERNAL, MODE_EXTERN, type, base_type, -1, ds.saw_inline);
                return 1;
            }
            if ( ds.storage == (int)TYPDEF ) {
                /* A typedef in a block belongs to that block. */
                for (;;) {
                    if (strlen(type->name) != 0) {
                        sym = addloc(type->name, type, ID_VARIABLE, type->kind, 0);
                        if (sym)
                            sym->storage = TYPDEF;
                    }
                    if (cmatch(';'))
                        return 1;
                    if (cmatch(',') == 0) {
                        errorfmt("A typedef cannot have an initialiser", 0);
                        junk();
                        return 1;
                    }
                    {
                        DeclSpecs cont;

                        carry_inline(&cont, ds.saw_inline);
                        type = dodeclare2(&base_type, MODE_TYPEDEF, &cont);
                    }
                    if (type == NULL)
                        return 1;
                }
            }
            if ( ds.storage == (int)LSTATIC )
                local_static = 1;
        }
        if ( local_static ) {
            char  namebuf[NAMESIZE * 2 + 10];
            snprintf(namebuf, sizeof(namebuf),"st_%s_%s", currfn->name, type->name);
            int pending = debug_size_pending(type);

            sym = addglb(namebuf, type, ID_VARIABLE, type->kind, 0, LSTATIC);
            /* Local statics are function-scoped. An inner block's static
               __func__ is the same object as the implicit array. */
            if (sym->implicit_func)
                multidef(type->name);
            if ( cmatch('=')) {
                sym->isassigned = 1;
                sym->initialised = 1;
                initials(namebuf, type);                
            } else {
                sym->bss_section = STRDUP(get_section_name(sym->ctype->namespace, c_bss_section));
            }
            if ( pending ) {
                debug_write_symbol(sym);
            }
        } else {
            int size = type->size;

            if  ( size < 0 ) size = 0;

            declared += size;                        
            sym = addloc(type->name, type, ID_VARIABLE, type->kind, Zsp - declared);
            if ( cmatch('=')) {
                sym->isassigned = 1;
                sym->initialised = 1;
                if ( type->kind == KIND_STRUCT && rcmatch('{') == 0 ) {
                    /* struct S s = t;  Copy the object, as s = t does.
                       heir1 leaves the source address in the staging buffer. */
                    Type *expr_type = NULL;
                    int vconst;
                    zdouble val;
                    LVALUE dest = {0};
                    char *before, *start;

                    Zsp = modstk(Zsp - declared, KIND_NONE, NO, YES);
                    declared = 0;
                    getloc(sym, 0);
                    zpush();
                    setstage(&before, &start);
                    expression(&vconst, &val, &expr_type);
                    clearstage(before, start);
                    dest.ltype = type;
                    dest.symbol = sym;
                    dest.indirect_kind = KIND_STRUCT;
                    dest.val_type = KIND_STRUCT;
                    if ( expr_type && expr_type->kind == KIND_STRUCT &&
                         (type->tag == NULL || expr_type->tag == NULL || type->tag == expr_type->tag) ) {
                        putstk(&dest);
                    } else {
                        errorfmt("Cannot assign to aggregate", 0);
                        zpop();
                    }
                } else if ( type->kind == KIND_STRUCT || type->kind == KIND_ARRAY ) {
                    /* Known size: the data image is emitted first, then
                       modstk, then the copy. ld sp,hl stays next to
                       copy_to_stack so the peephole can drop the reload of
                       SP. Run-time stores are buffered while Zsp already
                       names the allocated object, and replayed after the
                       copy. An unsized or flexible tail is sized by the
                       walk and stays on the run-time store path. */
                    char newname[NAMESIZE * 2 + 20];
                    int fixed = nc_auto_fixed(type);
                    int alloc_size;

                    snprintf(newname, sizeof(newname),"auto_%s_%s",currfn->name, sym->name);
                    if (fixed) {
                        int newsp = Zsp - declared;
                        int oldsp = Zsp;

                        Zsp = newsp;
                        declared = 0;
                        nc_auto_begin(sym);
                        alloc_size = initials(newname, type);
                        Zsp = oldsp;
                        Zsp = modstk(newsp, KIND_NONE, NO, YES);
                    } else {
                        alloc_size = initials(newname, type);
                        declared += (alloc_size - size);
                        if ( type->kind == KIND_ARRAY ) {
                            sym->offset.i -= (alloc_size -size);
                            sym->size += (alloc_size - size);
                        }
                        Zsp = modstk(Zsp - declared, KIND_NONE, NO, YES);
                        declared = 0;
                    }
                    copy_to_stack(newname, 0, alloc_size);
                    if (fixed)
                        nc_auto_end();
                } else {
                    Kind expr;
                    Type *expr_type;
                    char *before, *start;
                    int   vconst;
                    zdouble val;

                    int empty_init = 0;
                    int braced = 0;

                    Zsp = modstk(Zsp - (declared - type->size), KIND_NONE, NO, YES);
                    declared = 0;
                    /* C90: one expression, optionally in braces (`int n = { 3 }`,
                       `int v = { id(3) }`). C23 (N2900): `int n = {}` is zero. */
                    if (rcmatch('{')) {
                        cmatch('{');
                        if (cmatch('}'))
                            empty_init = 1;
                        else
                            braced = 1;
                    }
                    if (empty_init) {
                        LVALUE lval = {0};

                        lval.ltype = type;
                        lval.val_type = type->kind;
                        lval.const_val = 0;
                        load_constant(&lval);
                        gen_store_to_tos(type->kind);
                    } else {
                        setstage(&before, &start);
                        {
                            /* L"..." decays to a pointer to one wide unit.
                               &L"..." is that pointer's address: void *
                               or a pointer to an array of wide units.
                               &L"..."[i] is one unit again. A cast on
                               the string is the conversion. A cast in
                               sizeof, on another arm, or on another
                               argument is not. */
                            wide_lit_expr_reset();
                            expr = expression(&vconst, &val, &expr_type);
                            {
                                int array_addr = expr_type && ispointer(expr_type) &&
                                    expr_type->ptr && ispointer(expr_type->ptr);

                                if (!wide_ptr_cast_expr_seen() && wide_lit_expr_seen() &&
                                    ispointer(type) &&
                                    !wide_lit_ptr_target(type, array_addr))
                                    errorfmt("Cannot initialise a pointer from a wide string", 1);
                            }
                        }

                        if ( expr_type->kind == KIND_VOID ) {
                            warningfmt("void","Assigning from a void expression");
                        }

                        check_pointer_namespace(type, expr_type);
                        if ( vconst && expr != type->kind ) {
                            // It's a constant that doesn't match the right type
                            LVALUE  lval={0};
                            clearstage(before, 0);
                            lval.ltype = type;
                            lval.val_type = type->kind;
                            lval.const_val = val;
                            apply_hex_constant(&lval);
                            load_constant(&lval);
                        } else {
                            if ( ispointer(expr_type) && !ispointer(type) ) {
                                UT_string  *str;
                                utstring_new(str);
                                utstring_printf(str,"Incompatible pointer type to non-pointer. From ");
                                type_describe(expr_type, str);
                                utstring_printf(str, " to ");
                                type_describe(type, str);
                                warningfmt("incompatible-pointer-types","%s", utstring_body(str));
                                utstring_free(str);
                            }
                            /* Convert before the flush so the initializer is still the tail. */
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
                        gen_store_to_tos(type->kind);
                        if (braced) {
                            cmatch(',');
                            needchar('}');
                        }
                    }
                }
            }
            // Written here: an initialised array has its final offset and size only now
            debug_write_symbol(sym);
        }
    } while ( cmatch(','));
    needchar(';');
    return 1;
}

/* A block-scope extern names the file-scope object and hides an
   automatic of the same name. The local is an alias, popped with the
   block. storage stays EXTERNAL and offset.p designates the global,
   so the load path does not treat the name as a stack slot.
   A repeated extern in the same block is the same alias. An automatic
   already declared in that block is a second declaration. */
static void push_extern_alias(SYMBOL *global)
{
    SYMBOL *alias;

    if (infunc == 0 || global == NULL || global->name[0] == 0)
        return;
    alias = findloc(global->name);
    if (alias != NULL && alias->level == ncmp) {
        if (alias->storage == EXTERNAL) {
            alias->ctype = global->ctype;
            alias->type = global->type;
            alias->size = global->size;
            alias->flags = global->flags;
            alias->isassigned = global->isassigned;
            alias->isconst = global->isconst;
            alias->ident = global->ident;
            alias->offset.p = global;
            return;
        }
        multidef(global->name);
        return;
    }
    alias = addloc(global->name, global->ctype, global->ident, global->type, 0);
    if (alias == NULL)
        return;
    alias->storage = EXTERNAL;
    alias->size = global->size;
    alias->flags = global->flags;
    alias->isassigned = global->isassigned;
    alias->isconst = global->isconst;
    alias->offset.p = global;
}

/* 1 when two declarations of one object have the same type. A pointer to a function is
   compared by type_matches, which knows about old-style parameter lists. */
static int decl_type_matches(Type *a, Type *b)
{
    if ( a == b )
        return 1;
    if ( a->kind != b->kind )
        return 0;
    if ( a->kind == KIND_FUNC )
        return type_matches(a, b) && type_matches(b, a);
    if ( (a->kind == KIND_PTR || a->kind == KIND_CPTR || a->kind == KIND_ARRAY) && a->ptr && b->ptr ) {
        if ( a->isconst != b->isconst || a->isvolatile != b->isvolatile )
            return 0;
        if ( a->kind == KIND_ARRAY && a->len != -1 && b->len != -1 && a->len != b->len )
            return 0;
        return decl_type_matches(a->ptr, b->ptr);
    }
    return generic_same_type(a, b);
}

/* addglb gives an extern symbol the type of its latest declaration, so a different type
   has to be reported before the call. */
static void check_extern_type(Type *type)
{
    SYMBOL    *prev = findglb(type->name);
    UT_string *output;

    if ( prev == NULL || prev->storage != EXTERNAL || prev->ctype == NULL
         || prev->ctype == type_int         /* an undeclared name, taken as int */
         || (type->kind == KIND_FUNC && prev->ctype->kind == KIND_FUNC)
         || decl_type_matches(prev->ctype, type) )
        return;
    utstring_new(output);
    utstring_printf(output, "Declaration of '%s': ", type->name);
    type_describe(type, output);
    utstring_printf(output, " - does not match declaration at %s : ", prev->declared_location);
    type_describe(prev->ctype, output);
    errorfmt("%s", 0, utstring_body(output));
    utstring_free(output);
}

/* Install the declarators already parsed, then any further names after a comma. */
static Type *declare_global_declarators(enum storage_type storage, decl_mode mode, Type *type, Type *base_type, int32_t ataddress, int saw_inline)
{
    SYMBOL *sym;

    while ( 1 ) {
        char  drop_name[NAMESIZE * 2];
        int   alloc_size;

        if ( type == NULL ) {
            break;
        }

        blanks();
        if ( strlen(type->name) == 0 ) {
            // Struct defined
            close_param_tag_scope();
            needchar(';');
            return type;
        }

        force_main_stdc(type);

        if ( type->kind == KIND_FUNC && (type->flags & (FASTCALL|SMALLC)) == FASTCALL && array_len(type->parameters) > 1) {
            warningfmt("incorrect-function-declspec","Cannot define function '%s' as __z88dk_fastcall __stdc when it has more than 1 argument",type->name);
            type->flags ^= FASTCALL;
        }

        if ( rcmatch('{') && type->kind == KIND_FUNC) {
            declfunc(type, storage);
            return type;
        }
        /* Not a definition: parameter tags end with this declarator. */
        close_param_tag_scope();

        // A file static sized by its initialiser gets its record once sized; other globals get theirs at the end of the file
        int pending = storage == LSTATIC && debug_size_pending(type);

        /* addglb replaces an extern symbol's type, so the compare below
           never sees the old convention. Remember it and warn here.
           The new type is the one the symbol keeps. */
        uint32_t prev_conv = 0;
        int prev_func = 0;
        int prev_implicit = 0;
        if ( type->kind == KIND_FUNC ) {
            SYMBOL *prev = findglb(type->name);

            if ( prev != NULL && prev->ctype != NULL && prev->ctype->kind == KIND_FUNC ) {
                prev_func = 1;
                prev_conv = prev->ctype->flags;
                prev_implicit = prev->implicit_decl;
            }
        }

        check_extern_type(type);
        sym = addglb(type->name, type, ID_VARIABLE, type->kind, 0, storage);
        if ( prev_func && sym != NULL && sym->ctype == type
             && prev_implicit == 0 && type->funcattrs.explicit_conv ) {
            const uint32_t conv = (uint32_t)(SMALLC | FASTCALL | CALLEE | SDCCDECL);

            if ( ((prev_conv ^ type->flags) & conv) != 0 ) {
                warningfmt("incompatible-function-types",
                    "Declaration of '%s' has a calling convention that does not match the declaration at %s; this declaration is used",
                    type->name, sym->declared_location);
            }
        }
        /* Calling-convention bits a call and a frame have to share. */
        if (sym != NULL && type->kind == KIND_FUNC && sym->ctype != NULL
            && sym->ctype->kind == KIND_FUNC && sym->ctype != type) {
            const uint32_t conv = (uint32_t)(SMALLC | FASTCALL | CALLEE | SDCCDECL);

            if (sym->implicit_decl && type_matches(sym->ctype, type)) {
                /* The first sight was a call. This declaration is the convention. */
                if (type->funcattrs.explicit_conv
                    && ((sym->ctype->flags ^ type->flags) & conv) != 0) {
                    warningfmt("incompatible-function-types",
                        "Declaration of '%s' changes the calling convention from the implicit declaration at %s; calls before this declaration used the implicit convention",
                        type->name, sym->declared_location);
                }
                sym->ctype->flags = type->flags;
                sym->ctype->funcattrs.explicit_conv = type->funcattrs.explicit_conv;
                sym->ctype->funcattrs.params_offset = type->funcattrs.params_offset;
                sym->ctype->funcattrs.interrupt = type->funcattrs.interrupt;
                sym->ctype->funcattrs.shortcall_rst = type->funcattrs.shortcall_rst;
                sym->ctype->funcattrs.shortcall_value = type->funcattrs.shortcall_value;
                sym->ctype->funcattrs.hlcall_module = type->funcattrs.hlcall_module;
                sym->ctype->funcattrs.hlcall_addr = type->funcattrs.hlcall_addr;
                sym->flags = type->flags;
                sym->implicit_decl = 0;
                snprintf(sym->declared_location, sizeof(sym->declared_location), "%s:%d", Filename, lineno);
            } else if (sym->implicit_decl == 0 && type->funcattrs.explicit_conv
                       && ((sym->ctype->flags ^ type->flags) & conv) != 0) {
                warningfmt("incompatible-function-types",
                    "Declaration of '%s' has a calling convention that does not match the declaration at %s; the earlier declaration is used",
                    type->name, sym->declared_location);
            }
        }
        sym->isassigned = 1; // Assigned to 0
     
        snprintf(drop_name, sizeof(drop_name), "%s", type->name);


        // Handle the @ syntax. If the address is wrapped in ( ) then we can assign something to it
        if ( cmatch('@')) {
            Kind valtype;
            double val;
            char brackets = 0;

            
            if ( cmatch('(')) {
                brackets = 1;
            }

            constexpr(&val,&valtype, 1);

            if ( brackets ) {
                needchar(')');
            }

            // If initialised, the drop name should be something different
            snprintf(drop_name, sizeof(drop_name), "__extern_%s", type->name);            
            type->value = val;
            sym->storage = storage;
            sym->initialised = 1;
            sym->flags |= ASSIGNED_ADDR;
        }

        // Handle the sdcc way of declaring variables at address
        if ( ataddress != -1 ) {
            type->value = ataddress;
            sym->storage = storage;
            sym->flags |= ASSIGNED_ADDR;
            sym->initialised = 1;
            // If initialised, the drop name should be something different
            snprintf(drop_name, sizeof(drop_name), "__extern_%s", type->name);                        
        }

        sym->isassigned = 1;
        /* File scope has no local table. Inside a function the alias
           hides an automatic and ends with the block. */
        if (infunc)
            push_extern_alias(sym);
        if ( cmatch(';')) {
            /* The declarator ended with no initialiser. The bss name is
               recorded here. dumpvars skips EXTERNAL, so a pure extern
               declaration emits no storage. A file-scope extern with
               '=' is a definition and takes the branch below. */
            sym->bss_section = STRDUP(get_section_name(sym->ctype->namespace, c_bss_section));
            if ( pending ) {
                debug_write_symbol(sym);
            }
            return type;
        } else if ( cmatch(',')) {
            sym->bss_section = STRDUP(get_section_name(sym->ctype->namespace, c_bss_section));
            if ( pending ) {
                debug_write_symbol(sym);
            }
            {
                DeclSpecs cont;

                carry_inline(&cont, saw_inline);
                type = dodeclare2(&base_type, mode, &cont);
            }
            continue;
        } 

        /* C89 3.5.7: a block-scope declaration with linkage has no
           initialiser. File scope is outside this check, so
           extern int x = 1 there stays a definition. */
        if (infunc && storage == EXTERNAL && rcmatch('=')) {
            errorfmt("A block-scope declaration with linkage cannot have an initialiser", 0);
            while (ch() != ';' && ch() != 0)
                gch();
            cmatch(';');
            return type;
        }

        if ( type->kind == KIND_FUNC ) {
            errorfmt("Cannot initialise function '%s' to a constant", 1, type->name);
            junk();
            return type;
        }

        needchar('=');
        sym->initialised = 1;
        alloc_size = initials(drop_name, type);
        if ( pending ) {
            debug_write_symbol(sym);
        }

        if ( sym->flags & ASSIGNED_ADDR ) {
            // Copy from local to the supplied address
            gen_switch_section(c_init_section);
            copy_to_extern(drop_name, type->name, alloc_size);
        }

        if ( cmatch(';')) {
            return type;
        }
        needchar(',');
        {
            DeclSpecs cont;

            carry_inline(&cont, saw_inline);
            type = dodeclare2(&base_type, mode, &cont);
        }
    }
    return NULL;
}

/* parse() calls declare_func_kr() when dodeclare() returns NULL. A leading
   static has already been consumed. Keep that LSTATIC for the one K&R
   definition. The next dodeclare() clears it, so it cannot stick. */
static int kr_pending_storage = -1;

Type *dodeclare(enum storage_type storage)
{
    DeclSpecs ds;
    Type *base_type = NULL;
    Type *type;
    decl_mode mode = MODE_NONE;

    init_specs(&ds, 1, 1);
    kr_pending_storage = -1;

    gen_emit_line(lineno);
    type = dodeclare2(&base_type, MODE_NONE, &ds);
    if ( type == NULL ) {
        if ( ds.consumed == 0 && ds.storage == (int)LSTATIC )
            kr_pending_storage = (int)LSTATIC;
        return ds.consumed ? type_void : NULL;
    }
    if ( ds.storage >= 0 )
        storage = (enum storage_type)ds.storage;
    if ( storage == TYPDEF )
        mode = MODE_TYPEDEF;
    else if ( storage == EXTERNAL )
        mode = MODE_EXTERN;
    return declare_global_declarators(storage, mode, type, base_type, ds.ataddress, ds.saw_inline);
}

Type *make_type(Kind kind, Type *tag)
{
    Type *type = CALLOC(1,sizeof(*type));

    type->len = 1;
    type->kind = kind;
    switch ( kind ) {
    case KIND_CHAR:
        type->size = 1;
        break;
    case KIND_INT:
    case KIND_FLOAT16:
    case KIND_ACCUM16:
        type->size = 2;
        break;
    case KIND_CPTR:
        type->size = 3;  // TODO: far flag
        break;
    case KIND_LONG:
    case KIND_ACCUM32:
        type->size = 4;
        break;
    case KIND_LONGLONG:
        type->size = 8;
        break;
    case KIND_DOUBLE:
        type->size =  c_fp_size;
        break;
    case KIND_STRUCT:
        type->size = tag->size;
        break;
    default:
        type->size = 2;
        break;
    }
    return type;
}

// Parse a declaration
// mode = 0 = normal
// mode = 1 = typedef
// mode = 2 = cast
/* A bare `T;` is not diagnosed and emits nothing. `T = ...` is. */
static void skip_quoted(char quote)
{
    gch();
    while (eof == 0) {
        if (ch() == 0) {
            preprocess();
            continue;
        }
        if (ch() == '\\') {
            gch();
            if (ch() == 0)
                preprocess();
            else
                gch();
            continue;
        }
        if (ch() == quote) {
            gch();
            return;
        }
        gch();
    }
}

/* `T = 1;` names a typedef, not an object. Skip the statement without
   storing it. A `;` inside quotes is not the end, and a `}` we did not
   open closes the block. */
static int reject_typedef_assignment(Type *type, char *namebuf, DeclSpecs *ds)
{
    SYMBOL *sym;
    int depth = 0;

    if (ds == NULL || namebuf[0] != 0 || type->name[0] == 0)
        return 0;
    blanks();
    if (ch() != '=' || nch() == '=')
        return 0;
    sym = findloc(type->name);
    if (sym == NULL)
        sym = findglb(type->name);
    if (sym == NULL || sym->storage != TYPDEF)
        return 0;
    errorfmt("Typedef '%s' is not a variable", 0, type->name);
    while (eof == 0) {
        if (ch() == 0) {
            preprocess();
            continue;
        }
        if (ch() == '"' || ch() == '\'') {
            skip_quoted(ch());
            continue;
        }
        if (ch() == '{') {
            depth++;
            gch();
            continue;
        }
        if (ch() == '}') {
            if (depth == 0)
                break;
            depth--;
            gch();
            continue;
        }
        if (ch() == ';' && depth == 0)
            break;
        gch();
    }
    if (ch() == ';')
        gch();
    ds->consumed = 1;
    return 1;
}

Type *dodeclare2(Type **base_type, decl_mode mode, DeclSpecs *ds)
{
    char namebuf[NAMESIZE];
    Type *type;
    int   flags = 0;
    int   banked = 0;
    /* Lives for the whole function. reject_inline_on_object reads it
       after this block, including on the parameter-list path. */
    DeclSpecs nested;

    namebuf[0] = 0;

    if ( base_type != NULL && *base_type != NULL ) {
        type = CALLOC(1,sizeof(*type));
        *type = **base_type;
        if ( ds != NULL )
            banked = ds->banked;
    } else {
        if ( ds == NULL ) {
            init_specs(&nested, 0, 0);
            ds = &nested;
        }
        if ( (type = parse_type(ds)) == NULL ) {
            return NULL;
        }
        banked = ds->banked;
        if ( ds->permit_storage && ds->storage >= 0 ) {
            if ( ds->storage == (int)TYPDEF )
                mode = MODE_TYPEDEF;
            else if ( ds->storage == (int)EXTERNAL )
                mode = MODE_EXTERN;
        }
        if ( base_type )
            *base_type = type;

        // Parse for z88dk flags
        while (blanks(), rcmatch('_')) {
            if ( amatch("__LIB__") ) {
                flags |= LIBRARY;
            } else if ( amatch("__CALLEE__") ) {
                flags |= CALLEE;
            } else if ( amatch("__FASTCALL__") ) {
                flags |= FASTCALL;
            } else if ( amatch("__SAVEFRAME__") ) {
                flags |= SAVEFRAME;
            } else {
                break;
            }
        }
    }

    // For port8/16 don't do much else beyond 
    if ( type->kind == KIND_PORT8 || type->kind == KIND_PORT16 ) {
        double dval;
        Kind   valtype;

        constexpr(&dval, &valtype, 1);
        if (dval < 0) {
            errorfmt("Negative Size Illegal", 0);
            dval = (-dval);
        }
        if ( kind_is_floating(valtype) )
            warningfmt("invalid-value","Unexpected floating point encountered, taking int value");
        type->value = dval;

        /* Words after the address are the cell type, not the port name.
           `unsigned __sfr` and `__sfr __at ... __banked` keep their accepted order. */
        while (swallow("const") || swallow("volatile") ||
               swallow("unsigned") || swallow("signed") ||
               swallow("char") || swallow("short") ||
               swallow("int") || swallow("long"))
            ;

        if ( symname(type->name) == 0 ) 
            illname(type->name);
        reject_inline_on_object(type, ds);
        return type;
    }

    if ( type->kind == KIND_STRUCT && rcmatch(';')) {
        reject_inline_on_object(type, ds);
        return type;
    }

    type = parse_decl(namebuf, type);

    if ( type != NULL && reject_typedef_assignment(type, namebuf, ds) )
        return NULL;

    if ( type != NULL ) {
        strcpy(type->name, namebuf);
    }

    reject_inline_on_object(type, ds);

    if ( type->kind == KIND_FUNC ) {
        type->flags |= flags;
        /* Leading __FASTCALL__ and __CALLEE__ are written conventions.
           __LIB__ and __SAVEFRAME__ are not. */
        if ( flags & (FASTCALL|CALLEE) )
            type->funcattrs.explicit_conv = 1;
    } else if ( banked ) {
        type->flags |= FARACC;
    }

    // Validate that structs are not weak if we have an instance
    if ( type->kind == KIND_STRUCT ) {
        if ( type->tag->weak && mode == MODE_NONE ) {
            errorfmt("Cannot declare an instance of incompletely defined struct '%s'",1,type->tag->name);
        }
        if ( type->size == -1 ) {
            type->size = type->len * type->tag->size;
        }
    }

    return type;
}

Type *default_function(const char *name)
{
    return default_function_with_type(name, type_int);
}

Type *default_function_with_type(const char *name, Type *return_type)
{
    Type *type = CALLOC(1,sizeof(*type));

    strcpy(type->name, name);
    type->kind = KIND_FUNC;
    type->funcattrs.oldstyle = 1;
    type->return_type = return_type;
    type->parameters = array_init(NULL);
    type->size = 0;
    type->len = 1;

    apply_default_convention(type);
    return type;
}

Type *asm_function(const char *name)
{
    Type *type = CALLOC(1,sizeof(*type));

    strcpy(type->name, name);
    type->kind = KIND_FUNC;
    type->funcattrs.oldstyle = 1;
    type->return_type = type_ulong;
    type->parameters = array_init(NULL);
    array_add(type->parameters, make_pointer(type_char));
    type->size = 0;
    type->len = 1;

    return type;
}


void declare_func_kr(void)
{
    char   sname[NAMESIZE];
    Type  *func;
    enum storage_type storage = STATIK;
    int    typed_param = 0;
    int    saved_block;
    int    own_scope;

    if ( kr_pending_storage == (int)LSTATIC )
        storage = LSTATIC;
    kr_pending_storage = -1;

    if ( symname(sname) == 0 ) {
        junk();
        return;
    }
    needchar('(');

    /* Same parameter-tag scope as a typed declarator. `{` keeps it.
       The tag id is not a C_LINE block number. */
    saved_block = current_block;
    own_scope = alloc_param_tag_scope();
    if (param_tag_block)
        close_param_tag_scope();
    current_block = own_scope;

    func = CALLOC(1,sizeof(*func));    
    func->kind = KIND_FUNC;
    func->size = 0;
    func->len = 1;        
    func->return_type = type_int;
    strcpy(func->name, sname);
    func->parameters = array_init(NULL);       

    while ( cmatch(')') == 0 ) {
        /* Check for a type, we may have an implicit int function return */
        DeclSpecs specs;
        Type *param;

        init_specs(&specs, 0, 0);
        param = parse_type(&specs);

        if ( param != NULL ) {
            typed_param = 1;
            param_array_depth++;
            param = dodeclare2(&param, MODE_NONE, &specs);
            param_array_depth--;
        } else {
            param = make_type(KIND_INT, NULL);
            if ( symname(param->name) == 0 ) {
                errorfmt("Illegal Argument Name: %s", 0, param->name);
                junk();
            }
        }

        /* `f(void)` is an empty list, as in a prototype. The ')' stays
           for the loop test. A void after a real parameter is not this. */
        if (param && param->kind == KIND_VOID && array_len(func->parameters) == 0
            && rcmatch(')'))
            continue;

        param = decay_function_parameter(decay_array_parameter(param));

        if ( check_existing_parameter(func, param) == 0 ) 
            array_add(func->parameters, param);
    
        if (ch() != ')' && cmatch(',') == 0) {
            warningfmt("syntax","Expected ','");
        }
    }
    parse_trailing_modifiers(func);
    force_main_stdc(func);
    /* `f();` declares the function. `{` or a K&R parameter list defines it.
       An empty list, or only bare names, supplies no parameter types. */
    if (cmatch(';')) {
        SYMBOL *sym;

        if (typed_param == 0)
            func->funcattrs.oldstyle = 1;
        finish_param_tag_scope(0, own_scope, saved_block);
        sym = addglb(func->name, func, ID_VARIABLE, func->kind, 0, storage);
        if (sym != NULL) {
            sym->isassigned = 1;
            if (sym->bss_section == NULL && sym->ctype != NULL)
                sym->bss_section = STRDUP(get_section_name(sym->ctype->namespace, c_bss_section));
        }
        return;
    }
    handle_kr_type_parameters(func);
    finish_param_tag_scope(1, own_scope, saved_block);
    // And start the function
    declfunc(func, storage);
}

static void handle_kr_type_parameters(Type *func)
{
    Type  *param;
    Type  *base_type = NULL;
    int    saw_inline = 0;

    while ( !rcmatch('{')) {
        int       i;
        int       cont;
        DeclSpecs field;

        cont = base_type != NULL;
        carry_inline(&field, cont ? saw_inline : 0);
        param_array_depth++;
        param = dodeclare2(&base_type, MODE_NONE, &field);
        param_array_depth--;
        if (cont == 0)
            saw_inline = field.saw_inline;
        if ( param == NULL ) {
            break;
        }
        param = decay_function_parameter(decay_array_parameter(param));
        /* A struct or union stays by value. The prototype path already
           lays that parameter out; this assignment uses the same type. */
        for ( i = 0; i < array_len(func->parameters); i++ ) {
            Type *existing = array_get_byindex(func->parameters,i);
            if ( strcmp( existing->name, param->name) == 0 ) {
                // Found the argument
                *existing = *param;
                break;
            }
        }
        if ( i == array_len(func->parameters) ) {
            warningfmt("invalid-function-definition","Found K&R declaration for unknown parameter '%s' for function '%s'",param->name, func->name);
        }
        if ( cmatch(',')) {
            // Nothing
        } else {
            needchar(';');
            base_type = NULL;
            saw_inline = 0;
        }
    }
}

void flags_describe(Type *type, int32_t flags, UT_string *output)
{
    if ( flags & SDCCDECL ) {
        utstring_printf(output,"__z88dk_sdccdecl ");
    }
    if ( (flags & SMALLC) == SMALLC ) {
        utstring_printf(output,"__smallc ");
    }
    if ( (flags & SMALLC) == 0 ) {
        utstring_printf(output,"__stdc ");
    }
    if ( flags & FASTCALL ) {
        utstring_printf(output,"__z88dk_fastcall ");
    }
    if ( flags & CALLEE ) {
        utstring_printf(output,"__z88dk_callee ");
    }  
    if ( flags & SAVEFRAME ) {
        utstring_printf(output,"__z88dk_saveframe ");
    }  
    if ( flags & NAKED ) {
        utstring_printf(output,"__naked ");
    }  
    if ( flags & CRITICAL ) {
        utstring_printf(output,"__critical ");
    }

    if ( flags & INTERRUPT ) {
        if ( type->funcattrs.interrupt < 0 ) {
            utstring_printf(output,"__interrupt ");
        } else {
            utstring_printf(output,"__interrupt(%d) ",type->funcattrs.interrupt);
        }
    }

    if ( flags & SHORTCALL ) {
        if ( flags & SHORTCALL_HL ) {
            utstring_printf(output,"__z88dk_shortcall_hl(%d,%d) ", type->funcattrs.shortcall_rst, type->funcattrs.shortcall_value);
        } else {
            utstring_printf(output,"__z88dk_shortcall(%d,%d) ", type->funcattrs.shortcall_rst, type->funcattrs.shortcall_value);
        }
    }

    if ( flags & HL_CALL ) {
        utstring_printf(output,"__z88dk_hl_call(%d,%d) ", type->funcattrs.hlcall_module, type->funcattrs.hlcall_addr);
    }

    if ( flags & NONBANKED ) {
        utstring_printf(output,"__nonbanked ");
    }

    // BANKED_STYLE_TICALC sets type->funcattrs.params_offset
    if ( type->funcattrs.params_offset && 
           ( c_banked_style != BANKED_STYLE_TICALC || !(type->flags & BANKED)  )
             ) {
        utstring_printf(output,"__z88dk_params_offset(%d) ", type->funcattrs.params_offset);
    }

}

void type_describe(Type *type, UT_string *output)
{
    char tail[100];
    int  i;

    tail[0] = 0;

    if ( type->ptr )
        type_describe(type->ptr,output);

    if ( type->namespace ) {
        utstring_printf(output,"%s ", type->namespace);
    }

    /* A pointer's own qualifiers follow the star: int * const.
       On every other kind they stay in front of the type word. */
    if ( type->kind != KIND_PTR && type->kind != KIND_CPTR ) {
        if ( type->isconst ) {
            utstring_printf(output,"const ");
        }

        if ( type->isvolatile ) {
            utstring_printf(output,"volatile ");
        }
    }

    if ( type->flags & FARACC ) {
        utstring_printf(output,"__banked ");
    }
   
    switch ( type->kind ) {
    case KIND_NONE:
        return;
    case KIND_VOID:
        utstring_printf(output, "void ");
        break;
    case KIND_CHAR:
        if (type->isbool)
            utstring_printf(output, "_Bool ");
        else
            utstring_printf(output,"%schar ",type->isunsigned ? "unsigned " : "");
        break;
    case KIND_SHORT:
        utstring_printf(output,"%sshort ",type->isunsigned ? "unsigned " : "");
        break;
    case KIND_INT:
        utstring_printf(output,"%sint ",type->isunsigned ? "unsigned " : "");
        break;
    case KIND_LONG:
        utstring_printf(output,"%slong ",type->isunsigned ? "unsigned " : "");
        break;
    case KIND_LONGLONG:
        utstring_printf(output,"%slong long ",type->isunsigned ? "unsigned " : "");
        break;
    case KIND_FLOAT:
    case KIND_DOUBLE:    
        utstring_printf(output,"double ");
        break;
    case KIND_FLOAT16:
        utstring_printf(output,"_Float16 ");
        break;
    case KIND_ACCUM16:
        utstring_printf(output,"_Accum ");
        break;
    case KIND_ACCUM32:
        utstring_printf(output,"long _Accum ");
        break;
    case KIND_ARRAY:
        if ( type->len == -1 ) {
            snprintf(tail, sizeof(tail),"[]");
        } else {
            snprintf(tail, sizeof(tail),"[%d]",type->len);
        }
        break;
    case KIND_PTR:
        utstring_printf(output,"*");
        if ( type->isconst )
            utstring_printf(output," const");
        if ( type->isvolatile )
            utstring_printf(output," volatile");
        break;
    case KIND_CPTR:
        utstring_printf(output,"*__far");
        if ( type->isconst )
            utstring_printf(output," const");
        if ( type->isvolatile )
            utstring_printf(output," volatile");
        break;
    case KIND_STRUCT:
        utstring_printf(output,"%s %s ",type->tag->isstruct ? "struct" : "union", type->tag->name);
        break;
    case KIND_FUNC:
        type_describe(type->return_type, output);
        utstring_printf(output,"%s(",type->name);
        for ( i = 0; i < array_len(type->parameters) ; i++ ) {
            if ( i ) utstring_printf(output,", ");
            type_describe(array_get_byindex(type->parameters,i), output);
        }
        utstring_printf(output,")");
        return;
    case KIND_ELLIPSES:
        utstring_printf(output,"...");
        return;
    case KIND_PORT8:
    case KIND_PORT16:
    case KIND_ENUM:
    case KIND_CARRY:
        break;
    }
    if ( !isspace(utstring_body(output)[utstring_len(output)-1])) {
        utstring_printf(output," ");
    }
    utstring_printf(output,"%s%s",type->name,tail);
    return;
}

/**
 * Check that we can assign two pointers
 * 
 * We can assign two pointers if:
 * 
 * - Same type exactly
 * - LHS is const X * and rhs is const X const *
 * - LHS is const void * and rhs is const * or just *
 * - LHS is volatile void * and rhs is anything
 */
int type_matches_pointer(Type *t1, Type *t2)
{
    Type *p1, *p2;

    if ( type_matches(t1, t2) ) {
        return 1;
    }

    p1 = t1->ptr;
    p2 = t2->ptr;

    if ( p1 == NULL || p2 == NULL ) return 0;

    // LHS is const void *, RHS is anything
    if ( p1->kind == KIND_VOID ) {
        if ( p1->isconst ) {
            if (p1->isvolatile) {
                return 1;
            }
            if (p2->isvolatile) {
                return 0;
            }
        } else if (  p1->isvolatile == 0 && p2->isvolatile ) {
            return 0;
        }
        return 1;
    } else {
        // Check that pointing to const objects of the same type
        if ( p1->kind == p2->kind && p1->isconst && p2->isconst ) {
            return 1;
        }
    }

    if ( p2->kind  == KIND_VOID ) {
        if ( p1->isvolatile == 0 && p2->isvolatile)
            return 0;
        if ( p1->isconst == 0 && p2->isconst)
            return 0;
        return 1;
    }

    return 0;
}

/* Top-level const and volatile on a parameter are not part of the
   function type. int b[const 2] matches int *b. Pointee qualifiers stay. */
static int match_param(Type *a, Type *b)
{
    char ac, bc, av, bv;
    int ok;

    ac = a->isconst;
    bc = b->isconst;
    av = a->isvolatile;
    bv = b->isvolatile;
    a->isconst = b->isconst = 0;
    a->isvolatile = b->isvolatile = 0;
    ok = type_matches(a, b);
    a->isconst = ac;
    b->isconst = bc;
    a->isvolatile = av;
    b->isvolatile = bv;
    return ok;
}

/**
 * Performs a rough match of types (ignoring array lengths)
 * 
 * \param t1 = prototype/LHS
 * \param t2 = definition/RHS
 * 
 * \retval 0 - Doesn't match
 * \retval 1 - Does match
 */
int type_matches(Type *t1, Type *t2)
{
    int i;

    // Allow promotion up to a CPTR
    if ( t1->kind != t2->kind && !(ispointer(t1) && t2->kind == KIND_ARRAY) && !(ispointer(t2) && t1->kind == KIND_ARRAY) && !(t1->kind == KIND_CPTR && (t2->kind == KIND_PTR || t2->kind == KIND_ARRAY)))
        return 0;

    if ( t1->isunsigned != t2->isunsigned )
        return 0;

    /* _Bool is an unsigned char in layout. It is not the same type. */
    if ( t1->isbool != t2->isbool )
        return 0;

    if ( t1->ptr && t2->ptr ) {
         if (type_matches(t1->ptr,t2->ptr) == 0 ) 
            return 0;
    } else if ( t1->ptr || t2->ptr ) {
        return 0;
    }

    if ( t1->return_type && t2->return_type ) {
        if (type_matches(t1->return_type,t2->return_type) == 0 )
            return 0;
    } else if ( t1->return_type || t2->return_type ) {
        return 0;
    }

    if ( t1->tag && t2->tag ) {
        if ( t1->tag != t2->tag ) 
           return 0;
    }  else if ( t1->tag || t2->tag ) {
       return 0;
    }

    if ( t1->fields && t2->fields) {
        if ( array_len(t1->fields) != array_len(t2->fields))
            return 0;
        for ( i = 0; i < array_len(t1->fields); i++ ) {
            Type *t1f = array_get_byindex(t1->fields, i);
            Type *t2f = array_get_byindex(t2->fields, i);
            if ( type_matches(t1f,t2f) == 0 )
                return 0;
        }
    } else if ( t1->fields || t2->fields ) {
        return 0;
    }
    if ( t1->funcattrs.oldstyle == 0 && t2->funcattrs.oldstyle == 0 ) {                
        if ( t1->parameters && t2->parameters) {
            if ( array_len(t1->parameters) != array_len(t2->parameters)) 
                return 0;
            for ( i = 0; i < array_len(t1->parameters); i++ ) {
                Type *t1f = array_get_byindex(t1->parameters, i);
                Type *t2f = array_get_byindex(t2->parameters, i);
                if ( match_param(t1f,t2f) == 0 )
                    return 0;
            }
        } else if ( t1->parameters || t2->parameters ) {
            return 0;
        }
    }

    if ( t1->isvolatile == 0 && t2->isvolatile)
        return 0;

    if ( t1->isconst == 0 && t2->isconst)
        return 0;

    /* If we get here then it's a good enough match */
    return 1;
}


static int get_parameter_size(Type *functype, Type *type)
{
    switch ( type->kind ) {
        case KIND_CHAR:
            return functype->flags & SDCCDECL ? 1 : 2;
        case KIND_CPTR:
            return 4;
        default:
            return type->size;
 }

}


/* C99 __func__: static const char __func__[] = "<function-name>".
   The bytes are written on the first use of the address. sizeof only
   needs the type size, so an unused name adds no rodata.
   An initialiser (static const char *p = __func__) does not see it.
   init() looks up the raw global name, as it does for any local static.
   A file-scope object already using the derived name is another
   definition. The marker is set only on the array created here. */
void implicit_func(void)
{
    char namebuf[NAMESIZE * 2 + 10];
    Type *elem;
    Type *arr;
    SYMBOL *sym;
    size_t len;

    if (currfn == NULL || currfn->name[0] == 0)
        return;
    len = strlen(currfn->name);
    snprintf(namebuf, sizeof(namebuf), "st_%s_%s", currfn->name, "__func__");
    sym = findglb(namebuf);
    if (sym != NULL) {
        /* A compiler-created array (marker set) is this identifier.
           Anything else with the derived name is a second definition. */
        if (!sym->implicit_func)
            multidef("__func__");
        return;
    }
    elem = CALLOC(1, sizeof(*elem));
    elem->kind = KIND_CHAR;
    elem->size = 1;
    elem->len = 1;
    elem->isconst = 1;
    arr = make_array(elem, (int32_t)len + 1);
    sym = addglb(namebuf, arr, ID_VARIABLE, KIND_ARRAY, 0, LSTATIC);
    sym->isassigned = 1;
    sym->initialised = 1;
    sym->implicit_func = 1;
    sym->scope_block = scope_block;
}

static void declfunc(Type *functype, enum storage_type storage)
{
    int where;


    currfn = findglb(functype->name);
    
    if ( currfn != NULL ) {
        if ( currfn->func_defined ) {
            errorfmt("Function '%s' was already defined at %s", 1, functype->name, currfn->declared_location);
            junk();
            currfn = NULL;
            close_param_tag_scope();
            return;
        }
        if ( storage == LSTATIC && currfn->storage != LSTATIC) {
            errorfmt("Static declaration of '%s' follows non-static declaration at %s",1,functype->name, currfn->declared_location);
        }
        int conv_ok = 1;

        if ( type_matches(currfn->ctype, functype) == 0 ) {
            UT_string *output;

            conv_ok = 0;
            utstring_new(output);

            utstring_printf(output,"Definition of '%s': ", functype->name);
            type_describe(functype, output);
            utstring_printf(output," - does not match declaration at %s : ",currfn->declared_location);
            type_describe(currfn->ctype, output);            
            errorfmt("%s",0,utstring_body(output));
            utstring_free(output);
            if ( currfn->ctype->kind != KIND_FUNC ) {
                currfn = NULL;
                close_param_tag_scope();
                return;
            }
        }
        /* An implicit call is not a prototype: the default convention was
           only what that call emitted. The definition decides the frame,
           the epilogue (ctype->flags & CALLEE) and every later call. */
        if (currfn->implicit_decl && currfn->ctype != NULL) {
            const uint32_t conv = (uint32_t)(SMALLC | FASTCALL | CALLEE | SDCCDECL);

            /* A return-type error already names the mismatch. Do not add
               a convention warning on that path. */
            if (conv_ok && ((currfn->ctype->flags ^ functype->flags) & conv) != 0) {
                warningfmt("incompatible-function-types",
                    "Definition of '%s' changes the calling convention from the implicit declaration at %s; calls before this definition used the implicit convention",
                    functype->name, currfn->declared_location);
            }
            currfn->implicit_decl = 0;
            currfn->ctype->flags = functype->flags;
            currfn->ctype->funcattrs.explicit_conv = functype->funcattrs.explicit_conv;
            currfn->ctype->funcattrs.params_offset = functype->funcattrs.params_offset;
            currfn->ctype->funcattrs.interrupt = functype->funcattrs.interrupt;
            currfn->ctype->funcattrs.shortcall_rst = functype->funcattrs.shortcall_rst;
            currfn->ctype->funcattrs.shortcall_value = functype->funcattrs.shortcall_value;
            currfn->ctype->funcattrs.hlcall_module = functype->funcattrs.hlcall_module;
            currfn->ctype->funcattrs.hlcall_addr = functype->funcattrs.hlcall_addr;
            currfn->flags = functype->flags;
            /* Later mismatches cite this definition, not the implicit call. */
            snprintf(currfn->declared_location, sizeof(currfn->declared_location), "%s:%d", Filename, lineno);
        } else {
            const uint32_t conv = (uint32_t)(SMALLC | FASTCALL | CALLEE | SDCCDECL);

            if (conv_ok && currfn->ctype != NULL && functype->funcattrs.explicit_conv
                && ((functype->flags ^ currfn->ctype->flags) & conv) != 0) {
                warningfmt("incompatible-function-types",
                    "Definition of '%s' has a calling convention that does not match the declaration at %s; the declaration is used",
                    functype->name, currfn->declared_location);
            }
            /* Convention bits come from the declaration. FASTCALL, CALLEE
               and SDCCDECL written only on the definition do not stay.
               NAKED, CRITICAL, SAVEFRAME and the other definition flags do. */
            currfn->flags = functype->flags = (functype->flags & ~conv) | currfn->ctype->flags;
        }
        if ( currfn->ctype->funcattrs.params_offset ) 
            functype->funcattrs.params_offset = currfn->ctype->funcattrs.params_offset;
        functype->funcattrs.shortcall_rst = currfn->ctype->funcattrs.shortcall_rst;
        functype->funcattrs.shortcall_value = currfn->ctype->funcattrs.shortcall_value;
        if (currfn->storage == EXTERNAL)
            currfn->storage = STATIK;
        debug_write_symbol(currfn);
    } else {
        currfn = addglb(functype->name, functype, ID_VARIABLE, functype->kind, 0, storage);
        currfn->flags = functype->flags;
    }
    currfn->func_defined = 1; 
    

    // Reset all local variables
    locptr = STARTLOC;
    // Setup local variables
    gen_switch_section(currfn->flags & NONBANKED ? c_home_section : c_code_section);
    


    infunc = 1; /* In a function for sure! */
    gen_critical_reset();
    
    where = c_params_offset + currfn->ctype->funcattrs.params_offset;

    /* If we use frame pointer we preserve previous framepointer on entry
        * to each function
        */

    if ( (c_debug_entry_points || (currfn->flags & SAVEFRAME )) &&
            (currfn->flags & NAKED) == 0)
        where += 2;

    if ( functype->flags & INTERRUPT ) {
        where += zinterruptoffset();
    }



    // Functions that return long long have a buffer stuffed into them
    if (functype->return_type->kind == KIND_LONGLONG ) {
        where += 2;
    }

    nl();
    {
        UT_string *str;

        utstring_new(str);
        flags_describe(functype, functype->flags, str);
        
        outfmt("; Function %s flags 0x%08x %s\n",functype->name,functype->flags, utstring_body(str));
        utstring_renew(str);
        type_describe(functype, str);        
        outfmt("; %s\n", utstring_body(str));
        utstring_free(str);
    }
    /* For SMALLC we need to start counting from the last argument */
    if ( (functype->flags & SMALLC) == SMALLC ) {
        int i;

        if (functype->return_type->kind == KIND_LONGLONG) {
            outfmt("; longlong stuffed pointer at sp+2 size(2)\n");
        }

        for ( i = array_len(functype->parameters) - 1; i >= 0; i-- ) {
            SYMBOL     *ptr;
            UT_string  *str;            
            Type       *ptype = array_get_byindex(functype->parameters, i);

            utstring_new(str);

            if ( (strlen(ptype->name) == 0 || ptype->name[0] == '0') && ptype->kind != KIND_ELLIPSES) {
                errorfmt("Function parameters (argument %d) must be named when defining a function",1,i);
                continue;
            } 
            // Create a local variable
            ptr = addloc(ptype->name, ptype, ID_VARIABLE, ptype->kind, where);
            type_describe(ptype, str);
            outfmt("; parameter '%s' at sp+%d size(%d)\n",utstring_body(str),where, ptype->size);
            utstring_free(str);
            ptr->isassigned = 1;
            where += get_parameter_size(functype,ptype);
        }
    } else {
        int i;
        ++scope_block;
        current_block = scope_block;
        for ( i = 0; i < array_len(functype->parameters); i++ ) {
            SYMBOL    *ptr;
            UT_string *str;            
            Type      *ptype = array_get_byindex(functype->parameters, i);

            utstring_new(str);
            
            if ( (strlen(ptype->name) == 0  || ptype->name[0] == '0') && ptype->kind != KIND_ELLIPSES) {
                errorfmt("Function parameters (argument %d) must be named when defining a function",1,i);
                continue;
            }
            // Create a local variable
            ptr = addloc(ptype->name, ptype, ID_VARIABLE, ptype->kind, where);

            type_describe(ptype, str);            
            outfmt("; parameter '%s' at %d size(%d)\n", utstring_body(str),where, ptype->size);  
            utstring_free(str);            
            ptr->isassigned = 1;            
            where += get_parameter_size(functype, ptype);
        }
    }

    gen_emit_line(lineno);

    prefix();
    outname(currfn->name, dopref(currfn));
    if (dopref(currfn) == NO) {
        nl();
        GlobalPrefix(); outname(currfn->name, YES); nl();
        prefix();
        outname(currfn->name, YES);
        // And now the clang version
        nl();
        GlobalPrefix(); outstr("__"); outname(currfn->name, YES); ;nl();
        prefix();
        outstr("__");
        outname(currfn->name, YES);
    }
    nl();
    reset_namespace();
        
    
   

    if ( (functype->flags & INTERRUPT) == INTERRUPT ) {
        gen_interrupt_enter(currfn);
    } else if ( (functype->flags & CRITICAL) == CRITICAL ) {
        gen_critical_enter();
    }

    gen_push_frame();

    if (array_len(functype->parameters) && (functype->flags & (FASTCALL|NAKED)) == FASTCALL ) {
        Type *fastarg = array_get_byindex(functype->parameters,array_len(functype->parameters) - 1);
        int   adjust = 1;

        if ( fastarg->size == 2 || fastarg->size == 1) 
            zpush();
        else if ( kind_is_floating(fastarg->kind) )
            gen_push_float(fastarg->kind);     
        else if ( fastarg->size == 4 || fastarg->size == 3)
            lpush();
        else if ( fastarg->kind == KIND_LONGLONG ) 
            llpush();
        else
            adjust = 0;

        if ( adjust ) {
            SYMBOL *ptr = findloc(fastarg->name);
            int     i;

            if ( ptr ) {
                ptr->offset.i = -get_parameter_size(functype,fastarg);
                /* The parameter loop already counted this argument, but the
                   caller left it in registers. modstk releases the prologue
                   push before callee cleanup, so it is not part of stackargs. */
                where -= get_parameter_size(functype, fastarg);
            } else {
                errorfmt("Something has gone very wrong, can't find parameter <%s>\n",1,fastarg->name);
            }

            if ( functype->flags & SMALLC ) {
                for ( i = 0; i < array_len(functype->parameters) - 1; i++ ) {
                    Type *arg = array_get_byindex(functype->parameters, i);
                    ptr = findloc(arg->name);
                    if ( ptr ) {
                        ptr->offset.i -= get_parameter_size(functype,fastarg);
                    }
                }
            }
        }
    }
    
    // Parameter records are written once their offsets are final (a fastcall
    // parameter has just been moved below the frame)
    {
        SYMBOL *ptr;

        for ( ptr = STARTLOC; ptr < locptr; ptr++ ) {
            debug_write_symbol(ptr);
        }
    }

    stackargs = where;
    lastst = STEXP;

    if (statement() != STRETURN && (functype->flags & NAKED) == 0 ) {
        /* C99 5.1.2.2.3: reaching the } that ends main returns 0.
           Load it before the epilogue so cleanup keeps HL. */
        if (strcmp(functype->name, "main") == 0
            && functype->return_type->kind == KIND_INT) {
            vconst(0);
            gen_leave_function(KIND_INT, NO);
        } else {
            if ( functype->return_type->kind != KIND_VOID && lastst != STASM) {
                warningfmt("return-type","Control reaches end of non-void function");
            }
            /* do a statement, but if it's a return, skip */
            /* cleaning up the stack */
            gen_leave_function(KIND_NONE, NO);
         }
    }
    goto_cleanup();
    write_held_data();

    Zsp = 0;
    infunc = 0; /* not in fn. any more */
    currfn = NULL;
    close_param_tag_scope();
    current_block = 0;
    /* Body setup re-adds these parameters above STARTLOC, and the next
       declarator — a prototype, or `T x` at file scope — is parsed before
       the next body setup. Drop them so the name cannot hide a typedef. */
    locptr = STARTLOC;
}


void parse_addressmod(void)
{
    SYMBOL    *sym;
    namespace *ns;

    char setter[NAMESIZE+1];
    char nsname[NAMESIZE+1];
    
    if ( symname(setter) == 0 ) {
        junk();
        errorfmt("Cannot parse __addressmod line - can't find a bank function", 1);
        return;
    }

    if ( symname(nsname) == 0 ) {
        junk();
        errorfmt("Cannot parse __addressmod line - can't find a namespace name", 1);
        return;
    }

    sym = findglb(setter);

    if ( sym == NULL || sym->ctype->kind != KIND_FUNC) {
        junk();
        errorfmt("Cannot find setter function <%s> for namespace <%s>",1, setter,nsname);
        return;
    }

    ns = CALLOC(1,sizeof(*ns));
    ns->name = STRDUP(nsname);
    ns->bank_function = sym;

    LL_APPEND(namespaces, ns);
}

namespace *get_namespace(const char *name)
{
    namespace *ns;

    LL_FOREACH(namespaces, ns) {
        if ( strcmp(ns->name, name) == 0 ) {
            return ns;
        }
    }
    return NULL;
}

static int parse_namespace(Type *type)
{
    namespace *ns;

    if (type == NULL || type->namespace != NULL)
        return 0;
    LL_FOREACH(namespaces, ns) {
        if (amatch(ns->name)) {
            type->namespace = ns->name;
            return 1;
        }
    }
    return 0;
}

void check_pointer_namespace(Type *lhs, Type *rhs)
{
    if ( ispointer(lhs) && ispointer(rhs) ) {
        Type *ctype2 = rhs;
        Type *ctype1 = lhs;
        do {
            if ( ctype1->namespace != ctype2->namespace ) {  // The string is shared
                UT_string *output;

                utstring_new(output);
                utstring_printf(output,"Cannot assign pointers with different namespaces: <");
                type_describe(lhs, output);
                utstring_printf(output,"> from <");
                type_describe(rhs, output);
                utstring_printf(output,">");
                errorfmt("%s",0,utstring_body(output));
                utstring_free(output);
                break;
            }
            ctype1 = ctype1->ptr;
            ctype2 = ctype2->ptr;
        } while ( ctype1 && ctype2 );          
    }
}


int isutype(Type *type)
{
    if (type->isunsigned || ispointer(type)) 
        return (1);
    return (0);
}
