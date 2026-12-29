 
#include "ccdefs.h"
#include "io.h"
#include "define.h" 
#include "utlist.h"

static void declfunc(Type *type, enum storage_type storage);
static void handle_kr_type_parameters(Type *func);
static void emit_global_ast(SYMBOL *sym, Node *init);

Type   *type_void = &(Type){ KIND_VOID, 1, 0, .len=1 };
/* `register` seen while parsing the current parameter's specifiers (it is otherwise swallowed) */
static int decl_saw_register;
/* Set while a declaration's storage class was found after a qualifier or type keyword
   (`const static int x`, `int const static y`): parse_type() then skips it. */
int decl_strip_storage;

/* The declaration being parsed may still meet a storage class (`int static x`,
   `word static x`, or the same split across lines). Nested parameter, member,
   and cast parses clear this so they do not take that storage. */
static int decl_allow_late_storage;
static int decl_late_seen;
static int decl_late_storage;
static int decl_strip_budget;
static int decl_leading_storage;
/* Storage class that applies to every name of this declarator list.
   0 means none. A late typedef or extern is not repeated on the next
   name, and the comma between names is left for the list loop. */
static int decl_list_storage;
/* Set while parsing a type name (parse_expr_type): an unspecified array
   bound (`[*]`, C2y) is legal there at every dimension, so the
   "must specify a dimension" guard in parse_decl_array is bypassed. */
static int decl_in_type_name;
Type   *type_carry = &(Type){ KIND_CARRY, 1, 0, .len=1 };
Type   *type_char = &(Type){ KIND_CHAR, 1, 0, .len=1 };
Type   *type_uchar = &(Type){ KIND_CHAR, 1, 1, .len=1 };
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



static void parse_namespace(Type *type);

/* C11 6.10.8.3: variable length arrays are optional. A present bound that is not an integer
   constant expression is that feature, and any type derived from one is variably modified. */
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
           } else {
               type->bit_size = val;
               /* `: 0` takes no space; it only ends the current run of bits
                  (align_struct removes the member) */
               if ( val == 0 )
                   type->bit_offset = -1;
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

void array_set_byindex(array *arr, int index, void *elem)
{
    if ( index < 0 || index >= arr->size ) {
        return;
    }
    arr->elems[index] = elem;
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

void array_insert(array *arr, int index, void *elem)
{
    int i;

    if ( index < 0 || index >= arr->size ) {
        return;
    }

    arr->elems = REALLOC(arr->elems, (arr->size + 1) * sizeof(arr->elems[0]));

    for ( i = arr->size; i > index; i-- ) {
        arr->elems[i] = arr->elems[i-1];
    }
    arr->elems[index] = elem;
    arr->size++;
}




Type *dodeclare2(Type **base_type, decl_mode mode);
static Type *dodeclare2_inner(Type **base_type, decl_mode mode);

/* Attributes seen before a declaration or after the declarator name are
   collected here, then merged into the function type by dodeclare2().
   `clear` records flags a collected attribute removes. */
typedef struct { Type t; uint32_t clear; } AttrBag;
static AttrBag pending_attrs;
void attr_skip_parens(void);


Type *find_enum(const char *name)
{
    SYMBOL *ptr = stc_find_tag(name, 0);

    if ( ptr == NULL )
        ptr = findglb(name);
    else if ( ptr->ident != ID_ENUM )
        return NULL;
    if ( ptr && ptr->ident == ID_ENUM ) {
        return ptr->ctype;
    }
    return NULL;
}

static Type *tag_hash = NULL;
static array *block_tags;       /* the tags declared in blocks, which tag_hash does not have */

/* A tag belongs to the block it is declared in */
void add_tag(Type *type)
{
    static int num_block_tags;
    char  key[NAMESIZE + 16];

    if ( ncmp == 0 || type->name[0] == '0' ) {
        HASH_ADD_STR(tag_hash, name, type);
        return;
    }
    if ( block_tags == NULL )
        block_tags = array_init(NULL);
    array_add(block_tags, type);
    snprintf(key, sizeof(key), "%s__block%d", type->name, ++num_block_tags);
    type->debug_tag = STRDUP(key);
    stc_new_symbol(type->name, type, ID_STRUCT_TAG, KIND_STRUCT, 1);
}

/* The struct or union tag of this name, innermost first */
Type *find_tag(const char *name)
{
    Type *t;
    SYMBOL *sym = stc_find_tag(name, 0);

    if ( sym )
        return sym->ident == ID_STRUCT_TAG ? sym->ctype : NULL;
    HASH_FIND_STR(tag_hash, name, t);

    return t;
}

Type *find_tag_field(Type *tag, const char *fieldname)
{
    size_t    i;
    for ( i = 0; i < array_len(tag->fields) ; i++ ) {
        Type *field = array_get_byindex(tag->fields, i);

        // Consider anonymous structs
        if ( strlen(field->name) == 0 && field->kind == KIND_STRUCT ) {
            size_t offset = field->offset;
            field = find_tag_field(field->tag, fieldname);

            // If we found it, return a copy of it and adjust the offset
            if ( field ) {
                Type *ret = CALLOC(1,sizeof(*ret));
                *ret = *field;
                ret->offset += offset;
                return ret;
            }
            continue;
        }
        if ( strcmp(field->name, fieldname) == 0 ) {
            return field;
        }
    }
    return NULL;
}





static Type *parse_decl_tail(Type *base_type);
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

    /* An enumerator declared in a block hides outer names until the block ends */
    if ( ncmp > 0 ) {
        ptr = stc_find_here(name);
        if ( ptr == NULL )
            ptr = stc_new_symbol(type->name, type, ID_VARIABLE, KIND_ENUM, 0);
        else if ( ptr->type != KIND_ENUM || ptr->size != value )
            multidef(name);
    } else {
        ptr = addglb(type->name, type, ID_VARIABLE, KIND_ENUM, 0, STATIK);
    }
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
        type->size = len * base_type->size;
    } else {
        type->size = -1;
    }
    return type;
}

int ispointer(Type *type)
{
    return type->kind == KIND_PTR || type->kind == KIND_CPTR;
}


static Type *parse_type(void);

/* The key of an enum tag declared in a block. Enums are compared by key, so a tag
   that is used again in the file gets a number: `E`, then `E_1`. */
static char *block_enum_key(const char *name)
{
    typedef struct { char *key; UT_hash_handle hh; } UsedKey;
    static UsedKey *used;
    SYMBOL  *file_tag = findglb(name);
    UsedKey *u;
    char     buf[NAMESIZE + 16];
    int      n = file_tag && file_tag->ident == ID_ENUM;

    for ( ;; n++ ) {
        snprintf(buf, sizeof(buf), n ? "%s_%d" : "%s", name, n);
        HASH_FIND_STR(used, buf, u);
        if ( u == NULL )
            break;
    }
    u = CALLOC(1, sizeof(*u));
    u->key = STRDUP(buf);
    HASH_ADD_KEYPTR(hh, used, u->key, strlen(u->key), u);
    return debug_enum_key(buf);
}

static Type *parse_enum(Type *type)
{
    Type *ptr;
    SYMBOL *tsym = NULL;
    Type *underlying = NULL;
    char sname[NAMESIZE];
    static int num_enums_defined = 0;

    type->kind = KIND_INT;
    type->len = 1;
    type->size = 2;
    type->isunsigned = c_default_unsigned;
    if ( symname(sname) == 0 )
        snprintf(sname, sizeof(sname),"0__anonenum_%d_%d", lineno, num_enums_defined++);

    /* C23 fixed underlying type: enum E : unsigned char { ... }. A colon that
       is not followed by a type is an unnamed bit-field (`enum E : 3;`). */
    if ( rcmatch(':') ) {
        int    klptr = lptr;
        Type  *base;

        cmatch(':');
        {
            int saved_late = decl_allow_late_storage;

            decl_allow_late_storage = 0;
            base = parse_type();
            decl_allow_late_storage = saved_late;
        }
        if ( base && kind_is_integer(base->kind) && base->kind != KIND_ENUM ) {
            underlying = base;
        } else {
            if ( base )
                errorfmt("The underlying type of an enum must be an integer type", 1);
            lptr = klptr;
        }
    }

    /* `enum E { ... }` in a block is a new tag there, even if an outer one is visible */
    int block_tag = ncmp > 0 && rcmatch('{');

    if ( block_tag ? (tsym = stc_find_tag(sname, 1)) == NULL : (ptr = find_enum(sname)) == NULL ) {
        ptr = make_enum(sname);
        if ( underlying ) {
            ptr->kind = underlying->kind;
            ptr->size = underlying->size;
            ptr->isunsigned = underlying->isunsigned;
            ptr->isshort = underlying->isshort;
        }
        if ( block_tag ) {
            ptr->enum_tag = block_enum_key(sname);
            stc_new_symbol(sname, ptr, ID_ENUM, type->kind, 1);
        } else
            addglb(sname, ptr,  ID_ENUM, type->kind, 0, LSTATIC);

        // Forward definition
        if ( rcmatch(';')) {
            return ptr;
        }
    } else if ( block_tag ) {
        ptr = tsym->ctype;
    }

    if ( array_len(ptr->fields) && rcmatch('{')) {
        // Redefinition
        SYMBOL *sym = block_tag ? tsym : findglb(sname);
        errorfmt("Redefinition of enum '%s', previously defined at %s",1, sname, sym->declared_location);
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
    // We're declaring a type that is an enum
    *type = *ptr;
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

        if ( elem->bit_size == 0 && elem->bit_offset == -1 ) {
            /* zero-width bitfield: the next member starts a new unit */
            if ( bitoffs ) {
                offset += ((bitoffs - 1) / 8) + 1;
                bitoffs = 0;
            }
            array_del_byindex(str->fields, i);
            i--;
            continue;
        }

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

static void publish_in_fields(Type *t, Type *tag)
{
    size_t i;

    if (t->fields == NULL)
        return;
    for (i = 0; i < array_len(t->fields); i++)
        publish_one(array_get_byindex(t->fields, i), tag, 0);
}

static void publish_struct_size(Type *tag)
{
    Type *t;
    SYMBOL *sym;
    size_t i;

    for (t = tag_hash; t != NULL; t = t->hh.next)
        publish_in_fields(t, tag);
    for (i = 0; block_tags != NULL && i < array_len(block_tags); i++)
        publish_in_fields(array_get_byindex(block_tags, i), tag);
    for (sym = symtab; sym != NULL; sym = sym->hh.next)
        publish_one(sym->ctype, tag, 0);
    for (sym = STARTLOC; sym < locptr; sym++)
        publish_one(sym->ctype, tag, 0);
}

/* Same-content test for a redefined tag (C23, N3037): members in the same
   order with the same names, types, offsets and bit-fields. An anonymous
   struct or union is compared by its members, and a named one by identity. */
static const Type *same_a, *same_b;     /* the tags being compared: they can point to themselves */

static int type_same(const Type *a, const Type *b)
{
    size_t i;

    if (a->kind != b->kind || a->size != b->size || a->isunsigned != b->isunsigned ||
        a->isconst != b->isconst || a->isvolatile != b->isvolatile || a->len != b->len ||
        a->offset != b->offset || a->bit_size != b->bit_size || a->bit_offset != b->bit_offset ||
        strcmp(a->name, b->name) != 0)
        return 0;
    if ((a->enum_tag == NULL) != (b->enum_tag == NULL) ||
        (a->enum_tag && strcmp(a->enum_tag, b->enum_tag) != 0))
        return 0;
    if ((a->ptr == NULL) != (b->ptr == NULL) || (a->ptr && !type_same(a->ptr, b->ptr)))
        return 0;
    if ((a->return_type == NULL) != (b->return_type == NULL) ||
        (a->return_type && !type_same(a->return_type, b->return_type)))
        return 0;
    if ((a->parameters == NULL) != (b->parameters == NULL))
        return 0;
    if (a->parameters) {
        if (array_len(a->parameters) != array_len(b->parameters))
            return 0;
        for (i = 0; i < array_len(a->parameters); i++)
            if (!type_same(array_get_byindex(a->parameters, i), array_get_byindex(b->parameters, i)))
                return 0;
    }
    if (a->tag != b->tag && !(a->tag && a->tag == same_a && b->tag == same_b)) {
        if (a->tag == NULL || b->tag == NULL || a->tag->name[0] != '0' || b->tag->name[0] != '0')
            return 0;
        if (a->tag->isstruct != b->tag->isstruct || !type_same(a->tag, b->tag))
            return 0;
    }
    if ((a->fields == NULL) != (b->fields == NULL))
        return 0;
    if (a->fields) {
        if (array_len(a->fields) != array_len(b->fields))
            return 0;
        for (i = 0; i < array_len(a->fields); i++)
            if (!type_same(array_get_byindex(a->fields, i), array_get_byindex(b->fields, i)))
                return 0;
    }
    return 1;
}

/* C23 (N3037): tags of one name and content are one type, whatever their scopes */
static int tags_compatible(const Type *a, const Type *b)
{
    int same;

    same_a = a;
    same_b = b;
    same = a->isstruct == b->isstruct && a->size > 0 && a->name[0] != '0' && type_same(a, b);
    same_a = same_b = NULL;
    return same;
}

/* The braces of a struct or union: reads the members into str and gives it its size */
static void parse_struct_body(Type *str, char isstruct)
{
    size_t  offset = 0;
    int     size = 0;
    Type *elem;
    Type *base_type = NULL;        
    needchar('{');
    do {
        // Read each field now */
        blanks();
        {
            int saved_late = decl_allow_late_storage;

            decl_allow_late_storage = 0;
            elem = dodeclare2(&base_type, MODE_NONE);
            decl_allow_late_storage = saved_late;
        }
        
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
            continue;
        }
        needchar(',');
    } while ( 1 );
    needchar('}');
    if ( isstruct ) {
        size = align_struct(str);
    }
    str->size = size;  // It's now defined
    str->weak = 0;
}

Type *parse_struct(Type *type, char isstruct)
{
    char    sname[NAMESIZE];
    Type   *str = NULL;
    static int num_structs;

    if ( symname(sname) ) {
        /* `struct S { ... }` and `struct S;` in a block are a new tag there, even if an
           outer one is visible */
        if ( ncmp > 0 && (rcmatch('{') || rcmatch(';')) ) {
            SYMBOL *sym = stc_find_tag(sname, 1);

            if ( sym && sym->ident != ID_STRUCT_TAG )
                errorfmt("'%s' is already the tag of an enum", 1, sname);
            str = sym ? sym->ctype : NULL;
        } else
            str = find_tag(sname);
        if ( str && str->weak == 0) {
            if (rcmatch('{')) {
                /* C23 (N3037): a repeat of the same definition is not an error */
                Type *again = CALLOC(1,sizeof(*again));

                again->kind = KIND_STRUCT;
                again->weak = 1;
                again->size = -1;
                again->fields = array_init(free_type);
                again->isstruct = isstruct;
                strcpy(again->name, sname);
                parse_struct_body(again, isstruct);
                if (str->isstruct != isstruct || str->size != again->size || !type_same(str, again)) {
                    errorfmt("Redefinition of %s '%s' with different content", 1, isstruct ? "struct" : "union", sname);
                    return NULL;
                }
            } 
            type->kind = KIND_STRUCT;
            type->size = str->size;
            type->tag = str;
            type->isstruct = isstruct;
            return type;
        } else if ( str == NULL ) {
            str = CALLOC(1,sizeof(*str));
            str->kind = KIND_STRUCT;
            str->weak = 1;
            str->size = -1;            
            str->fields = array_init(free_type);  
            str->isstruct = isstruct;
            strcpy(str->name, sname);
            add_tag(str);    
        }
        // It's a weak reference we should define it 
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
        parse_struct_body(str, isstruct);
        publish_struct_size(str);
        debug_write_type(str);
    }
    // TODO: Only pointers to weak structures are valid
    type->kind = KIND_STRUCT;
    type->tag = str;
    type->size = str->size;
    return type;
}

/* The next identifier, without consuming it. */
static int peek_ident(char *sname)
{
    int pos;
    Token *tok;

    blanks();
    pos = tk_current_line_start(current_tokeniser) + lptr;
    tk_align_to_buf_pos(current_tokeniser, pos);
    tok = tk_peek(current_tokeniser, 0);
    if (tok == NULL || tok->kind != TK_IDENT || tok->text == NULL)
        return 0;
    if (strlen(tok->text) >= NAMESIZE)
        return 0;
    strcpy(sname, tok->text);
    return 1;
}

/* Take the type a typedef names. What was written before the name still applies:
   `volatile uint8_t`, `far uint8_t`, or a named address space. */
static void take_typedef(Type *type, const Type *named)
{
    Type before = *type;

    *type = *named;
    type->isconst |= before.isconst;
    type->isvolatile |= before.isvolatile;
    type->isfar |= before.isfar;
    if ( before.namespace )
        type->namespace = before.namespace;
    if ( type->tag && type->size == -1 )
        type->size = type->tag->size;
}

static int chase_typedef(Type *type)
{
    SYMBOL *ptr;
    char sname[NAMESIZE];

    blanks();

    /* A local that is not a typedef hides every typedef of that name.
       An in-scope block typedef is that local and still matches.
       A local static deeper than the local does the same hide. */
    if (peek_ident(sname)) {
        SYMBOL *loc = findloc(sname);

        if (loc && stc_shadows(sname, loc->level))
            return -1;
        if (loc && loc->storage != TYPDEF)
            return -1;
        if (loc == NULL && stc_shadows(sname, -1))
            return -1;
    }

    /* A typedef declared in a block hides the file's, innermost first. */
    for ( ptr = locptr - 1; ptr >= STARTLOC; ptr-- ) {
        if ( ptr->storage == TYPDEF && !ptr->out_of_scope && amatch(ptr->name) ) {
            take_typedef(type, ptr->ctype);
            return 0;
        }
    }
    for ( ptr = symtab; ptr != NULL; ptr = ptr->hh.next ) {
        if (ptr->storage == TYPDEF && amatch(ptr->name)) {
            take_typedef(type, ptr->ctype);
            return 0;
        }
    }
    return -1;
}

/* inline, _Noreturn and _Alignas among the declaration specifiers. inline
   marks the function as a candidate for inlining (ADR 0144). _Noreturn is [[noreturn]]. Layout has no alignment
   requirements, so _Alignas is parsed and dropped. */
static void parse_function_specifiers(void)
{
    while (1) {
        if (swallow(KW_INLINE)) {
            pending_attrs.t.flags |= INLINE_FN;
            continue;
        } else if (swallow(KW_NORETURN)) {
            pending_attrs.t.flags |= NORETURN;
        } else if (swallow(KW_ALIGNAS)) {
            attr_skip_parens();
        } else if (swallow(KW_THREAD_LOCAL)) {
            /* One thread: thread storage is plain static or automatic storage. */
        } else {
            break;
        }
    }
}

// Read the base type 
static int more_on_this_line(void)
{
    int i;

    for ( i = lptr; line[i]; i++ ) {
        if ( line[i] != ' ' && line[i] != '\t' )
            return 1;
    }
    return 0;
}

/* C 6.7: the storage class may follow a qualifier or a type keyword, `const static int x`.
   Returns it when it is not the first token of the declaration, else 0 (the caller has
   already read a leading one). The position is left where it was. */
int scan_trailing_storage(void)
{
    int save = lptr, found = 0, first = 1, kw;

    for ( ;; ) {
        /* Stay on this line: reading on would refill line[], and lptr would index the wrong one. */
        if ( !more_on_this_line() )
            break;
        kw = tk_peek_kw_at_lptr();
        if ( kw == KW_STATIC || kw == KW_EXTERN || kw == KW_TYPEDEF ) {
            if ( first )
                break;
            found = kw == KW_STATIC ? LSTATIC : kw == KW_EXTERN ? EXTERNAL : TYPDEF;
            break;
        }
        if ( kw == KW_CONST || kw == KW_VOLATILE || kw == KW_RESTRICT || kw == KW_INLINE || kw == KW_NORETURN
             || kw == KW_CONSTEXPR || kw == KW_SIGNED || kw == KW_UNSIGNED || kw == KW_CHAR || kw == KW_SHORT
             || kw == KW_INT || kw == KW_LONG || kw == KW_FLOAT || kw == KW_DOUBLE || kw == KW_VOID || kw == KW_BOOL ) {
            swallow(kw);
            first = 0;
            continue;
        }
        break;
    }
    lptr = save;
    return found;
}

/* Take one storage class that is not the first token of the declaration.
   A class the same-line scan already counted is consumed and not counted again.
   A second class is an error. Returns 1 when a keyword was consumed. */
static int swallow_one_storage(void)
{
    int st;

    if ( !decl_allow_late_storage && !decl_strip_storage )
        return 0;
    if ( swallow(KW_STATIC) )
        st = LSTATIC;
    else if ( swallow(KW_EXTERN) )
        st = EXTERNAL;
    else if ( swallow(KW_TYPEDEF) )
        st = TYPDEF;
    else
        return 0;
    if ( decl_strip_budget > 0 ) {
        /* The same-line scan already counted this class. It is the
           declaration's storage class, so a later one is a second class. */
        decl_strip_budget--;
        decl_leading_storage = 1;
        return 1;
    }
    if ( decl_late_seen || decl_leading_storage )
        errorfmt("more than one storage class in this declaration", 0);
    decl_late_seen = 1;
    decl_late_storage = st;
    return 1;
}

/* const, volatile, constexpr, and a late storage class, in any order. */
static void swallow_qualifiers(Type *type)
{
    for ( ;; ) {
        if ( swallow(KW_CONSTEXPR) ) {
            type->isconst = 1;
            type->isconstexpr = 1;
        } else if ( swallow(KW_CONST) )
            type->isconst = 1;
        else if ( swallow(KW_VOLATILE) )
            type->isvolatile = 1;
        else if ( swallow_one_storage() )
            ;
        else
            break;
        parse_function_specifiers();
    }
}

/* Step over a storage class found between the type keywords (see scan_trailing_storage). */
static void skip_strayed_storage(void)
{
    while ( swallow_one_storage() )
        ;
}

/* The base type specifiers parse_type() has already taken, so that a later one is not accepted twice. */
struct spec_seen {
    int sign;       /* signed or unsigned */
    int has_int;
    int has_short;
    int longs;      /* how many `long` */
};

/* C 6.7.2: the type specifiers may come in any order, `int unsigned`, `long unsigned int`,
   `char signed`, `short unsigned`, but each only once. The main parse takes the usual order; this
   takes what is left of an integer type after it. A typedef name takes no further specifier. */
static void absorb_trailing_specifiers(Type *type, struct spec_seen *seen)
{
    if ( type->kind != KIND_CHAR && type->kind != KIND_INT && type->kind != KIND_LONG
         && type->kind != KIND_LONGLONG )
        return;
    if ( type->enum_tag || type->isbool )
        return;
    for ( ;; ) {
        if ( swallow(KW_CONST) ) {
            type->isconst = 1;
            continue;
        } else if ( swallow(KW_VOLATILE) ) {
            type->isvolatile = 1;
            continue;
        } else if ( swallow(KW_CONSTEXPR) ) {
            type->isconst = 1;
            type->isconstexpr = 1;
            continue;
        } else if ( swallow_one_storage() ) {
            continue;
        } else if ( !seen->sign && swallow(KW_UNSIGNED) ) {
            type->isunsigned = 1;
            seen->sign = 1;
        } else if ( !seen->sign && swallow(KW_SIGNED) ) {
            type->isunsigned = 0;
            type->explicitly_signed = 1;
            seen->sign = 1;
        } else if ( type->kind != KIND_CHAR && !seen->has_int && swallow(KW_INT) ) {
            seen->has_int = 1;
        } else if ( type->kind == KIND_INT && !seen->has_short && seen->longs == 0 && swallow(KW_SHORT) ) {
            type->isshort = 1;
            seen->has_short = 1;
        } else if ( type->kind == KIND_INT && !seen->has_short && seen->longs == 0 && swallow(KW_LONG) ) {
            type->kind = KIND_LONG;
            type->size = 4;
            seen->longs = 1;
        } else if ( type->kind == KIND_LONG && seen->longs == 1 && swallow(KW_LONG) ) {
            type->kind = KIND_LONGLONG;
            type->size = 8;
            seen->longs = 2;
        } else {
            break;
        }
        skip_strayed_storage();
    }
}

/* C89: a declaration with a storage class or a qualifier and no type is of int. */
int decl_implicit_int;      /* the caller read a storage class, or wants an int; for the next parse_type() */

/* A declarator follows, and not the name of a type that nothing declares */
int implicit_int_declarator(void)
{
    Token *tok, *next;
    int    i = 0;

    (void)tk_peek_kind_at_lptr();
    while ( (tok = tk_peek(current_tokeniser, i)) && tok->kind == TK_STAR )
        i++;
    if ( tok == NULL || tok->kind != TK_IDENT )
        return 0;
    next = tk_peek(current_tokeniser, i + 1);
    if ( next == NULL )
        return 0;
    switch ( next->kind ) {
    case TK_ASSIGN: case TK_SEMI: case TK_COMMA: case TK_LPAREN: case TK_RPAREN: case TK_LBRACK:
        return 1;
    default:
        return 0;
    }
}

/* Parse a struct, union or enum specifier. One in a parameter list belongs to the scope of that
   list, which is as deep as the outermost block of the body. */
static Type *parse_tagged(Type *type, int kw)
{
    static int raised;
    int   saved_ncmp = ncmp, saved_raised = raised;
    Type *ret;

    ncmp += param_scope_depth - raised;
    raised = param_scope_depth;
    ret = kw == KW_ENUM ? parse_enum(type) : parse_struct(type, kw == KW_STRUCT);
    ncmp = saved_ncmp;
    raised = saved_raised;
    return ret;
}

static Type *parse_type(void)
{
    Type *type = CALLOC(1,sizeof(*type));
    int   implicit_int = decl_implicit_int;
    int   typed = 0;
    struct spec_seen seen = { 0, 0, 0, 0 };
    int   from_typedef = 0;

    decl_implicit_int = 0;

    // Determine namespace
    parse_namespace(type);

    if ( swallow(KW_REGISTER) ) {
        decl_saw_register = 1;
        implicit_int = 1;
    }
    swallow(KW_AUTO);
    parse_function_specifiers();

    type->len = 1;
    /* const and volatile in either order, and more than once (C99: `const const int`).
       A storage class may sit among them (`const static int`). */
    swallow_qualifiers(type);

    if (swallow(KW_SFR)) {
        blanks();
        type->kind = KIND_PORT8;
        type->isvolatile = 1;       /* each access to a port counts */

        if ( swallow(KW_BANKED)) {
            type->kind = KIND_PORT16;
        }
        swallow(KW_AT);
        return type;
    }

    if (swallow(KW_FAR))
        type->isfar = 1;
    else if ( swallow(KW_NEAR))
        type->isfar = 0;

    if ( swallow(KW_SIGNED)) {
        type->isunsigned = 0;
        type->explicitly_signed = 1;
        type->kind = KIND_INT;
        type->size = 2;
        typed = 1;
        seen.sign = 1;
    } else if ( swallow(KW_UNSIGNED)) {
        type->isunsigned = 1;
        type->kind = KIND_INT;
        type->size = 2;
        typed = 1;
        seen.sign = 1;
    }

    /* `unsigned const int`: the qualifier follows the sign. */
    swallow_qualifiers(type);
    skip_strayed_storage();
    int declared_short = tk_peek_kw_at_lptr() == KW_SHORT;

    if ( swallow(KW_CHAR))  {
        type->kind = KIND_CHAR;
        type->size = 1;
        if ( type->explicitly_signed == 0 && c_default_unsigned ) {
            type->isunsigned = 1;
        }
    } else if ( (seen.has_int = swallow(KW_INT)) || swallow(KW_SHORT)) {
        skip_strayed_storage();
        if ( swallow(KW_ACCUM)) {
            type->kind = KIND_ACCUM16;
            type->size = 2;
        } else {
            if ( !seen.has_int && swallow(KW_INT) )
                seen.has_int = 1;
            type->kind = KIND_INT;
            type->size = 2;
            type->isshort = declared_short;
            seen.has_short = declared_short;
        }
    } else if ( swallow(KW_LONG)) {
        skip_strayed_storage();
        seen.longs = 1;
        if ( swallow(KW_DOUBLE)) {
            /* long double is double: there is no wider float */
            type->kind = KIND_DOUBLE;
            type->size = c_fp_size;
            return type;
        } else if ( swallow(KW_LONG)) {
            type->kind = KIND_LONGLONG;
            type->size = 8;
            seen.longs = 2;
        } else if ( swallow(KW_ACCUM)) {
            type->kind = KIND_ACCUM32;
            type->size = 4;
        } else {
            type->kind = KIND_LONG;
            type->size = 4;
        }
        if ( swallow(KW_INT) )
            seen.has_int = 1;
    } else if ( swallow(KW_FLOAT) || (swallow(KW_DOUBLE) && (swallow(KW_LONG), 1)) ) {    /* `double long` too */
        type->kind = KIND_DOUBLE;
        type->size = c_fp_size;
    } else if ( (tk_peek_kw_at_lptr() == KW_TYPEOF || tk_peek_kw_at_lptr() == KW_TYPEOF_UNQUAL)
                && tk_peek(current_tokeniser, 1) && tk_peek(current_tokeniser, 1)->kind == TK_LPAREN ) {
        /* typeof(type-name) or typeof(expression). Without '(', the name is an
           ordinary identifier (a variable or a typedef), which file scope already
           accepted. */
        int    unqual = tk_peek_kw_at_lptr() == KW_TYPEOF_UNQUAL;
        char   wasconst = type->isconst, wasvolatile = type->isvolatile;
        Type  *of;

        swallow(tk_peek_kw_at_lptr());
        needchar('(');
        of = parse_expr_type();
        if ( of == NULL ) {
            LVALUE lv = {0};
            int    is_lvalue;

            unevaluated++;
            is_lvalue = heir1(&lv);
            unevaluated--;
            of = expression_type(&lv, is_lvalue);
            if ( of == NULL )
                errorfmt("typeof needs a type or an expression", 1);
        }
        needchar(')');
        if ( of ) {
            *type = *of;
            type->name[0] = 0;
            type->isconst |= wasconst;
            type->isvolatile |= wasvolatile;
            if ( unqual ) {
                type->isconst = 0;
                type->isvolatile = 0;
            }
        }
    } else if ( tk_peek_kw_at_lptr() == KW_BOOL && chase_typedef(type) == 0 ) {
        /* a user typedef named bool wins over the C23 keyword */
    } else if ( swallow(KW_BOOL)) {
        /* bool is a byte type: conversions to it are not normalised to 0/1 */
        type->kind = KIND_CHAR;
        type->size = 1;
        type->isunsigned = 1;
        type->isbool = 1;
    } else if ( swallow(KW_FLOAT16)) {
        type->kind = KIND_FLOAT16;
        type->size = 2;
    } else if ( swallow(KW_ACCUM)) {
        type->kind = KIND_ACCUM16;
        type->size = 2;
    } else if ( swallow(KW_VOID)) {
        type->kind = KIND_VOID;
        type->size = 1;
    } else if ( tk_match_kind_at_lptr(TK_ELLIPSIS)) {
        type->kind = KIND_ELLIPSES;
    } else if ( swallow(KW_ENUM)) {
        char  wasconst = type->isconst, wasvolatile = type->isvolatile;
        Type *etype = parse_tagged(type, KW_ENUM);

        /* parse_enum() hands back the enum's one shared type; a qualified use is a copy of it. */
        if ( etype && (wasconst || wasvolatile) ) {
            Type *qual = CALLOC(1, sizeof(*qual));

            *qual = *etype;
            qual->isconst |= wasconst;
            qual->isvolatile |= wasvolatile;
            return qual;
        }
        return etype;
    } else if ( swallow(KW_STRUCT)) {
        return parse_tagged(type, KW_STRUCT);
    } else if ( swallow(KW_UNION)) {
        return parse_tagged(type, KW_UNION);
    } else {
        int saw_sign = seen.sign;
        int was_unsigned = type->isunsigned;
        int chased = chase_typedef(type);

        /* `unsigned const word` keeps the sign already parsed. A typedef
           alone does not: chase_typedef copied that type as it was declared. */
        if ( saw_sign && chased == 0 ) {
            type->isunsigned = was_unsigned;
            type->explicitly_signed = !was_unsigned;
        }
        if ( chased < 0 && typed == 0 ) {
            int bare = decl_in_type_name && rcmatch(')') && (type->isconst || type->isvolatile);   /* `(const)n` */

            if ( !bare && (decl_in_type_name || type->isconstexpr || !(implicit_int || type->isconst || type->isvolatile)
                 || !implicit_int_declarator()) ) {
                FREENULL(type);
                return NULL;
            }
            ext_check("implicit-int", "removed-in-c23", "a declaration without a type");
            type->kind = KIND_INT;
            type->size = 2;
            type->isunsigned = c_default_unsigned;
            if ( implicit_int < 2 || tk_peek(current_tokeniser, 1)->kind != TK_LPAREN )     /* not `main()` */
                warningfmt("implicit-int", "A declaration without a type, assuming int");
        }
        from_typedef = chased == 0;
    }

    // Successful
    if ( !from_typedef )
        absorb_trailing_specifiers(type, &seen);
    parse_function_specifiers();        /* `void inline f(void)`: the specifiers may follow the type */
    return type;
}

/* Map a __preserves_regs register name to its PRESERVE_* bit(s). Accepts the
   8-bit registers and the 16-bit pairs; case-insensitive. Unknown names (e.g.
   the alt-bank regs, or a typo) contribute nothing — conservative. */
static uint16_t preserve_reg_mask(const char *n)
{
    char b[8]; int i = 0;
    for (; n[i] && i < (int)sizeof(b) - 1; i++)
        b[i] = (n[i] >= 'A' && n[i] <= 'Z') ? (char)(n[i] + 32) : n[i];
    b[i] = 0;
    if (!strcmp(b, "a"))  return PRESERVE_A;
    if (!strcmp(b, "b"))  return PRESERVE_B;
    if (!strcmp(b, "c"))  return PRESERVE_C;
    if (!strcmp(b, "d"))  return PRESERVE_D;
    if (!strcmp(b, "e"))  return PRESERVE_E;
    if (!strcmp(b, "h"))  return PRESERVE_H;
    if (!strcmp(b, "l"))  return PRESERVE_L;
    if (!strcmp(b, "ix")) return PRESERVE_IX;
    if (!strcmp(b, "iy")) return PRESERVE_IY;
    if (!strcmp(b, "af")) return PRESERVE_A;              /* F not a value reg */
    if (!strcmp(b, "bc")) return PRESERVE_B | PRESERVE_C;
    if (!strcmp(b, "de")) return PRESERVE_D | PRESERVE_E;
    if (!strcmp(b, "hl")) return PRESERVE_H | PRESERVE_L;
    return 0;
}

static int apply_modifier(Type *type, int kw);

/* Attributes seen before a declaration (`[[noreturn]] void f(void)`) or after
   the declarator name are collected here, then merged into the function type
   by dodeclare2(). `clear` records flags a collected attribute removes. */

static int modifier_kw(int kw)
{
    switch (kw) {
    case KW_Z88DK_FASTCALL: case KW_FASTCALL_LEGACY:
    case KW_Z88DK_CALLEE: case KW_CALLEE_LEGACY:
    case KW_Z88DK_SAVEFRAME: case KW_SAVEFRAME_LEGACY:
    case KW_LIB_LEGACY:
    case KW_SMALLC: case KW_STDC: case KW_NAKED: case KW_CRITICAL:
    case KW_INTERRUPT: case KW_BANKED: case KW_NONBANKED:
    case KW_Z88DK_HL_CALL: case KW_Z88DK_SDCCDECL: case KW_SDCCCALL:
    case KW_Z88DK_PARAMS_OFFSET: case KW_Z88DK_SHORTCALL:
    case KW_Z88DK_SHORTCALL_HL: case KW_PRESERVES_REGS:
        return 1;
    }
    return 0;
}

/* Attribute name -> modifier keyword. Used for [[z88dk::name]] and for
   __attribute__((name)). scc_lib is the attribute spelling of __LIB__. */
static const struct { const char *name; int kw; } attr_modifiers[] = {
    {"callee", KW_Z88DK_CALLEE},        {"fastcall", KW_Z88DK_FASTCALL},
    {"saveframe", KW_Z88DK_SAVEFRAME},  {"scc_lib", KW_LIB_LEGACY},
    {"smallc", KW_SMALLC},              {"stdc", KW_STDC},
    {"naked", KW_NAKED},                {"critical", KW_CRITICAL},
    {"interrupt", KW_INTERRUPT},        {"banked", KW_BANKED},
    {"nonbanked", KW_NONBANKED},        {"hl_call", KW_Z88DK_HL_CALL},
    {"sdccdecl", KW_Z88DK_SDCCDECL},    {"sdcccall", KW_SDCCCALL},
    {"params_offset", KW_Z88DK_PARAMS_OFFSET},
    {"shortcall", KW_Z88DK_SHORTCALL},  {"shortcall_hl", KW_Z88DK_SHORTCALL_HL},
    {"preserves_regs", KW_PRESERVES_REGS},
    {NULL, 0}
};

/* Standard / GNU attributes that are accepted and have no effect here. */
static const char *attr_ignored[] = {
    "maybe_unused", "unused", "used", "fallthrough", "reproducible", "unsequenced",
    "always_inline", "noinline", "inline", "pure", "const", "cold", "hot",
    "nothrow", "leaf", "format", "nonnull", "returns_nonnull", "malloc",
    "visibility", "weak", "externally_visible", NULL
};

/* True if the next tokens start an attribute-specifier: `[[` or __attribute__ */
int attr_present(void)
{
    blanks();
    if (c_eof)
        return 0;
    if (tk_peek_kw_at_lptr() == KW_ATTRIBUTE)
        return 1;
    if (!rcmatch('['))
        return 0;
    Token *t = tk_peek(current_tokeniser, 1);
    return t && t->kind == TK_LBRACK;
}

/* Skip one balanced ( ... ) group if present. */
void attr_skip_parens(void)
{
    int depth = 0;
    if (tk_peek_kind_at_lptr() != TK_LPAREN)
        return;
    do {
        TokenKind k = tk_peek_kind_at_lptr();
        if (k == TK_EOF) {
            errorfmt("Unterminated attribute argument list", 1);
            return;
        }
        if (k == TK_LPAREN) depth++;
        else if (k == TK_RPAREN) depth--;
        tk_match_kind_at_lptr(k);
    } while (depth > 0);
}

static int attr_name_eq(const char *name, const char *want)
{
    size_t n = strlen(name);
    /* __name__ spelling is the same attribute as name */
    if (n > 4 && strncmp(name, "__", 2) == 0 && strcmp(name + n - 2, "__") == 0) {
        return strlen(want) == n - 4 && strncmp(name + 2, want, n - 4) == 0;
    }
    return strcmp(name, want) == 0;
}

/* Is attribute `name` the modifier `want`, as it stands or with the z88dk_ prefix
   (`__attribute__((z88dk_callee))`, as llvm-z80 and <sys/compiler.h> write it)? */
static int attr_modifier_eq(const char *name, const char *want)
{
    char bare[NAMESIZE];
    size_t n = strlen(name);

    if (attr_name_eq(name, want)) return 1;
    if (n > 4 && strncmp(name, "__", 2) == 0 && strcmp(name + n - 2, "__") == 0) {
        name += 2;
        n -= 4;
    }
    if (n <= 6 || n - 6 >= sizeof bare || strncmp(name, "z88dk_", 6) != 0) return 0;
    memcpy(bare, name + 6, n - 6);
    bare[n - 6] = 0;
    return strcmp(bare, want) == 0;
}

/* Optional ("text") argument of nodiscard / deprecated. Returns a copy of the
   text, or NULL if there is none. Anything else in the parentheses is skipped. */
static char *attr_message_arg(void)
{
    double mark;
    char  *msg = NULL;

    if (tk_peek_kind_at_lptr() != TK_LPAREN)
        return NULL;
    tk_match_kind_at_lptr(TK_LPAREN);
    if (qstr(&mark, NULL) >= 0) {
        msg = STRDUP((char *)&glbq[(int)mark]);
        gltptr = (int)mark;
    }
    while (tk_peek_kind_at_lptr() != TK_RPAREN && tk_peek_kind_at_lptr() != TK_EOF)
        tk_match_kind_at_lptr(tk_peek_kind_at_lptr());
    needchar(')');
    return msg;
}

/* One attribute: [ns::]name[(args)]. `gnu` is set inside __attribute__((..)),
   where the z88dk names are accepted unqualified. Effects land in `bag`. */
static void parse_one_attribute(Type *bag, int gnu)
{
    char name[NAMESIZE], ns[NAMESIZE] = "";
    int  i, kw = 0;

    if (symname(name) == 0) {
        errorfmt("Expecting an attribute name", 1);
        return;
    }
    if (rcmatch(':') ) {
        cmatch(':');
        needchar(':');
        strcpy(ns, name);
        if (symname(name) == 0) {
            errorfmt("Expecting an attribute name after '::'", 1);
            return;
        }
    }

    {
        int z = strcmp(ns, "z88dk") == 0;
        int g = (ns[0] == 0 && gnu) || strcmp(ns, "gnu") == 0 || strcmp(ns, "__gnu__") == 0;
        if (z || g) {
            for (i = 0; attr_modifiers[i].name; i++) {
                if (attr_modifier_eq(name, attr_modifiers[i].name)) {
                    kw = attr_modifiers[i].kw;
                    break;
                }
            }
        }
    }
    if (kw) {
        apply_modifier(bag, kw);
        if (kw == KW_STDC || kw == KW_SDCCCALL || kw == KW_Z88DK_SDCCDECL)
            pending_attrs.clear |= SMALLC | FLOATINGDECL;
        if (kw == KW_NONBANKED)
            pending_attrs.clear |= BANKED;
        return;
    }
    if ((ns[0] == 0 || strcmp(ns, "gnu") == 0 || strcmp(ns, "__gnu__") == 0) &&
        (attr_name_eq(name, "noreturn") || attr_name_eq(name, "_Noreturn"))) {
        bag->flags |= NORETURN;
        attr_skip_parens();
        return;
    }
    if (ns[0] == 0 || strcmp(ns, "gnu") == 0 || strcmp(ns, "__gnu__") == 0) {
        if (attr_name_eq(name, "deprecated")) {
            bag->flags |= DEPRECATED;
            bag->deprecated_msg = attr_message_arg();
            return;
        }
        if (attr_name_eq(name, "nodiscard") || attr_name_eq(name, "warn_unused_result")) {
            bag->flags |= NODISCARD;
            bag->nodiscard_msg = attr_message_arg();
            return;
        }
    }
    if (ns[0] == 0 || strcmp(ns, "gnu") == 0 || strcmp(ns, "__gnu__") == 0) {
        if (attr_name_eq(name, "always_inline") || attr_name_eq(name, "inline")) {
            bag->flags |= INLINE_FN;
            attr_skip_parens();
            return;
        }
        if (attr_name_eq(name, "noinline")) {
            bag->flags |= NOINLINE;
            attr_skip_parens();
            return;
        }
    }
    if (ns[0] == 0 || strcmp(ns, "gnu") == 0 || strcmp(ns, "__gnu__") == 0) {
        /* GNU pure (reads memory) and const (reads none), C23 reproducible and unsequenced */
        if (attr_name_eq(name, "pure") || attr_name_eq(name, "const")
            || attr_name_eq(name, "reproducible") || attr_name_eq(name, "unsequenced")) {
            bag->flags |= PUREATTR;
            attr_skip_parens();
            return;
        }
    }
    for (i = 0; attr_ignored[i]; i++) {
        if (attr_name_eq(name, attr_ignored[i])) {
            attr_skip_parens();
            return;
        }
    }
    warningfmt("attributes", "Ignoring unknown attribute '%s%s%s'", ns, ns[0] ? "::" : "", name);
    attr_skip_parens();
}

/* Parse one attribute-specifier, `[[a, b::c(x)]]` or `__attribute__((a, b))`,
   applying it to `type`. Unknown attributes are skipped, as C23 requires. */
static void parse_attribute_specifier(Type *type)
{
    if (swallow(KW_ATTRIBUTE)) {
        needchar('(');
        needchar('(');
        if (!rcmatch(')')) {
            do {
                if (rcmatch(')')) break;
                parse_one_attribute(type, 1);
            } while (cmatch(','));
        }
        needchar(')');
        needchar(')');
        return;
    }
    needchar('[');
    needchar('[');
    if (!rcmatch(']')) {
        do {
            if (rcmatch(']')) break;
            parse_one_attribute(type, 0);
        } while (cmatch(','));
    }
    needchar(']');
    needchar(']');
}

/* Collect attributes that appear before a declaration or after its name. */
void attr_parse_pending(void)
{
    while (attr_present())
        parse_attribute_specifier(&pending_attrs.t);
}

/* A leading _Noreturn specifier applies to the declaration that follows */
void attr_set_noreturn(void)
{
    pending_attrs.t.flags |= NORETURN;
}

/* A leading inline specifier applies to the declaration that follows */
void attr_set_inline(void)
{
    pending_attrs.t.flags |= INLINE_FN;
}

void attr_clear_pending(void)
{
    memset(&pending_attrs, 0, sizeof(pending_attrs));
}

/* Merge collected attributes into a function type. */
static void attr_merge_into(Type *dst, const Type *src, uint32_t clear)
{
    dst->flags &= ~clear;
    dst->flags |= src->flags;
    if (src->deprecated_msg) dst->deprecated_msg = src->deprecated_msg;
    if (src->nodiscard_msg)  dst->nodiscard_msg = src->nodiscard_msg;
    if (src->flags & INTERRUPT)  dst->funcattrs.interrupt = src->funcattrs.interrupt;
    if (src->flags & SHORTCALL) {
        dst->funcattrs.shortcall_rst = src->funcattrs.shortcall_rst;
        dst->funcattrs.shortcall_value = src->funcattrs.shortcall_value;
    }
    if (src->flags & HL_CALL) {
        dst->funcattrs.hlcall_module = src->funcattrs.hlcall_module;
        dst->funcattrs.hlcall_addr = src->funcattrs.hlcall_addr;
    }
    if (src->funcattrs.params_offset) dst->funcattrs.params_offset = src->funcattrs.params_offset;
    if (src->funcattrs.sdcccall)      dst->funcattrs.sdcccall = src->funcattrs.sdcccall;
    dst->funcattrs.preserved_regs |= src->funcattrs.preserved_regs;
}


/* __z88dk_fastcall(1) takes two parameters of one or two bytes, the last in
   HL and the other in DE. With one parameter it is plain __z88dk_fastcall. */
static int fastcall1_param_ok(const Type *t)
{
    return t && !kind_is_floating(t->kind) && t->kind != KIND_STRUCT
        && t->kind != KIND_LONGLONG && t->kind != KIND_ELLIPSES
        && (t->size == 1 || t->size == 2);
}
static void check_fastcall1(Type *type)
{
    int n = type->parameters ? (int)array_len(type->parameters) : 0;
    if (n <= 1) { type->flags &= ~FASTCALL1; return; }
    if (n != 2 || type->funcattrs.hasva
        || (type->return_type && type->return_type->kind == KIND_STRUCT)
        || !fastcall1_param_ok(array_get_byindex(type->parameters, 0))
        || !fastcall1_param_ok(array_get_byindex(type->parameters, 1))) {
        errorfmt("__z88dk_fastcall(1) needs exactly two char/int/pointer parameters ('%s')", 1, type->name);
        type->flags &= ~FASTCALL1;
    }
}

/* Apply one function modifier whose keyword `kw` has already been consumed.
   Any parenthesised arguments are still in the stream. Shared by the
   __keyword spellings and the [[z88dk::name]] / __attribute__((name)) forms.
   Returns 0 if `kw` is not a function modifier. */
static int apply_modifier(Type *type, int kw)
{
    char shortcall_hl = 0;

    if (kw == KW_Z88DK_FASTCALL || kw == KW_FASTCALL_LEGACY) {
        if( type->parameters && array_len(type->parameters) != 1 ) {
            warningfmt("sdcc-compat", "SDCC only supports a single parameter for __z88dk_fastcall\n");
        }
        if( type->parameters && array_len(type->parameters) &&
           ((Type *)array_get_byindex(type->parameters, array_len(type->parameters) - 1))->kind == KIND_STRUCT ) {
            errorfmt("__z88dk_fastcall doesn't support struct as only parameter\n",1);
            return 1;
        }
        type->flags |= FASTCALL;
        type->flags &= ~FLOATINGDECL;
        /* __z88dk_fastcall(1): the parameter before the last rides DE. */
        blanks();
        if (kw == KW_Z88DK_FASTCALL && ch() == '(') {
            int p = lptr + 1;
            while (line[p] == ' ' || line[p] == '\t') p++;
            if (isdigit((unsigned char)line[p])) {
                double val = 0;
                Kind   valtype;
                needchar('(');
                if (constexpr(&val, &valtype, 0) == 0)
                    errorfmt("Expecting a convention number (0 or 1) for __z88dk_fastcall", 1);
                needchar(')');
                if ((int)val == 1)
                    type->flags |= FASTCALL1;
                else if ((int)val != 0)
                    errorfmt("Unsupported __z88dk_fastcall(%d) (expected 0 or 1)", 1, (int)val);
            }
        }
    } else if (kw == KW_Z88DK_CALLEE || kw == KW_CALLEE_LEGACY) {
        type->flags |= CALLEE;
        type->flags &= ~FLOATINGDECL;
    } else if (kw == KW_LIB_LEGACY) {
        type->flags |= LIBRARY;
    } else if (kw == KW_Z88DK_SAVEFRAME || kw == KW_SAVEFRAME_LEGACY) {
        type->flags |= SAVEFRAME;
    } else if (kw == KW_SMALLC) {
        type->flags |= SMALLC;
        type->flags &= ~FLOATINGDECL;
    } else if (kw == KW_STDC) {
        type->flags &= ~(SMALLC|FLOATINGDECL);
    } else if (kw == KW_NAKED) {
        type->flags |= NAKED;
        return 1;
    } else if ( kw == KW_CRITICAL) {
        type->flags |= CRITICAL;
        return 1;
    } else if ( kw == KW_INTERRUPT) {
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
    } else if ( kw == KW_BANKED) {
        type->flags |= BANKED;
        if (c_banked_style == BANKED_STYLE_TICALC)
            type->funcattrs.params_offset = 4;
    } else if ( kw == KW_Z88DK_HL_CALL) {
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

    } else if ( kw == KW_NONBANKED) {
        type->flags &= ~BANKED;
        type->flags |= NONBANKED;
    } else if ( kw == KW_Z88DK_SDCCDECL) {
        type->flags |= SDCCDECL;
        type->flags &= ~(SMALLC|FLOATINGDECL);
        return 1;
    } else if ( kw == KW_SDCCCALL) {
        /* __sdcccall(N): SDCC's calling-convention ABI selector.
           (1) = the register convention; (0) is the all-stack + SDCC char
           convention, which __z88dk_sdccdecl already models — alias to it. */
        double   val = 1;
        Kind     valtype;
        needchar('(');
        if ( constexpr(&val, &valtype, 0) == 0 )
            errorfmt("Expecting an ABI version (0 or 1) for __sdcccall", 1);
        needchar(')');
        type->funcattrs.sdcccall = (int)val;
        type->flags &= ~(SMALLC|FLOATINGDECL);
        if ( (int)val == 1 ) {
            /* kc160 has no SDCC port — zsdcc builds it in z80 mode, so it
               takes the plain-z80 sc1 ABI (which our reg helpers encode).
               Rabbit/eZ80 use a different ABI (HL int-return, different
               2nd-arg regs) — not yet implemented. gbz80/808x differ too. */
            if ( IS_RABBIT() || IS_EZ80() || IS_GBZ80() || IS_808x() )
                errorfmt("__sdcccall(1) is only supported on z80/z180/z80n/kc160", 1);
            type->flags |= SDCCCALL1;
        } else if ( (int)val == 0 ) {
            type->flags |= SDCCDECL;   /* alias of __z88dk_sdccdecl */
        } else {
            errorfmt("Unsupported __sdcccall ABI version %d (expected 0 or 1)", 1, (int)val);
        }
        return 1;
    } else if ( kw == KW_Z88DK_PARAMS_OFFSET) {
        needchar('(');
        double   val;
        Kind     valtype;

        if (constexpr(&val,&valtype, 0) == 0 ) {
            errorfmt("Expecting a constant expression for __z88dk_params_offset", 1);
            val = 0;
        }
        type->funcattrs.params_offset = val;
        needchar(')');
    } else if ( kw == KW_Z88DK_SHORTCALL || (shortcall_hl = (kw == KW_Z88DK_SHORTCALL_HL))) { // __z88dk_shortcall(rstnumber, value)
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
    } else if ( kw == KW_Z88DK_SHORTCALL_HL) {
        type->flags |= SHORTCALL_HL;
    } else if (kw == KW_PRESERVES_REGS) {
        needchar('(');
        /* Comma-separated register names (a, f, b, c, …, af, bc, de, hl,
           ix, iy). Record the preserved set so the call-clobber model can
           keep a value resident in a preserved register across the call. */
        if (!rcmatch(')')) {
            do {
                char rname[NAMESIZE];
                if (symname(rname) == 0) { illname(rname); break; }
                type->funcattrs.preserved_regs |= preserve_reg_mask(rname);
            } while (cmatch(','));
        }
        needchar(')');
    } else {
        return 0;
    }
    return 1;
}

static void parse_trailing_modifiers(Type *type)
{
    if ( c_use_r2l_calling_convention == NO ) {
        type->flags |= SMALLC;
    }
    while (1) {
        if ( attr_present() ) {
            parse_attribute_specifier(type);
            continue;
        }
        int kw = tk_peek_kw_at_lptr();
        if ( kw == KW_NONE || kw == KW_CONST )
            break;
        if ( !modifier_kw(kw) )
            break;
        swallow(kw);
        apply_modifier(type, kw);
    }

    if ( (type->flags & (NAKED|CRITICAL) ) == (NAKED|CRITICAL) ) {
        errorfmt("Function '%s' is both __naked and __critical, this is not permitted", 1, type->name);
    }
}

/* C 6.7.6.3: a parameter that is an array or a function is a pointer. */
static Type *adjust_parameter(Type *param)
{
    Type *ptr;

    if ( param->kind == KIND_ARRAY ) {
        ptr = make_pointer(param->ptr);
        ptr->namespace = param->namespace;
    } else if ( param->kind == KIND_FUNC )
        ptr = make_pointer(param);
    else
        return param;
    strcpy(ptr->name, param->name);
    return ptr;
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

/* A (type){ ... } follows: a compound literal, as opposed to a parenthesised expression */
int compound_literal_ahead(void)
{
    int   save = lptr;
    int   found = 0;
    Type *ctype;

    if ( !rcmatch('(') )
        return 0;
    lptr++;
    if ( tk_peek_kind_at_lptr() != TK_EOF && (ctype = parse_expr_type()) != NULL && cmatch(')') && rcmatch('{') )
        found = 1;
    lptr = save;
    return found;
}

/* The integer value of a constant object, as its type holds it */
static int64_t const_object_wrap(Type *type, double v)
{
    int64_t x = (int64_t)v;

    if ( type->isbool )
        return x != 0;
    switch ( type->size ) {
    case 1:  return type->isunsigned ? (int64_t)(uint8_t)x  : (int64_t)(int8_t)x;
    case 2:  return type->isunsigned ? (int64_t)(uint16_t)x : (int64_t)(int16_t)x;
    case 4:  return type->isunsigned ? (int64_t)(uint32_t)x : (int64_t)(int32_t)x;
    default: return x;
    }
}

/* N3833: a const integer object with a constant initialiser is implicitly constexpr, unless it is volatile, or has
   external linkage. `implicit_ok` says the storage allows it (block scope, or static at file scope). */
static int const_object_eligible(Type *type, int implicit_ok)
{
    if ( type->isvolatile )
        return 0;
    /* an enum type is marked const internally, so its objects look const */
    if ( type->enum_tag )
        return 0;
    if ( implicit_ok && type->isconst && !type->isconstexpr && ext_rejected("c2y") )
        return 0;
    if ( !(type->isconstexpr || (implicit_ok && type->isconst)) )
        return 0;
    /* long long needs more than the double the value travels in */
    return type->kind == KIND_CHAR || type->kind == KIND_INT || type->kind == KIND_SHORT || type->kind == KIND_LONG;
}

static void note_const_object(SYMBOL *sym, Type *type, double v)
{
    sym->constexpr_valid = 1;
    sym->constexpr_val = const_object_wrap(type, v);
}

/* The initialiser that follows is up to the next `;` or `,` and is made only of constants, operators and names known to
   be constant, so parsing it ahead of time has no effect beyond finding its value. */
static int const_init_ahead(void)
{
    int depth = 0;

    (void)tk_peek_kind_at_lptr();
    for ( int i = 0; ; i++ ) {
        Token *t = tk_peek(current_tokeniser, i);

        if ( t == NULL )
            return 0;
        switch ( t->kind ) {
        case TK_SEMI:
        case TK_COMMA:
            if ( depth == 0 )
                return i > 0;
            break;
        case TK_LPAREN:
            depth++;
            break;
        case TK_RPAREN:
            if ( --depth < 0 )
                return 0;
            break;
        case TK_IDENT: {
            Token *next = tk_peek(current_tokeniser, i + 1);

            if ( next == NULL || next->kind == TK_LPAREN || t->text == NULL )
                return 0;
            if ( strcmp(t->text, "true") && strcmp(t->text, "false") ) {
                SYMBOL *ptr = find_const_object(t->text);

                if ( ptr == NULL ) {
                    ptr = findglb(t->text);
                    if ( ptr == NULL || ptr->ident != ID_ENUM )
                        return 0;
                }
            }
            break;
        }
        case TK_NUMBER: case TK_CHAR: case TK_KEYWORD:
        case TK_PLUS: case TK_MINUS: case TK_STAR: case TK_SLASH: case TK_PERCENT:
        case TK_AMP: case TK_PIPE: case TK_CARET: case TK_TILDE: case TK_BANG:
        case TK_SHL: case TK_SHR: case TK_LT: case TK_GT: case TK_LE: case TK_GE: case TK_EQ: case TK_NE:
        case TK_LAND: case TK_LOR: case TK_QUESTION: case TK_COLON:
            break;
        default:
            return 0;
        }
    }
}

/* After the `=` of a static object: its initialiser decides whether the object is a named constant. The
   parse position is left where it was. */
static void peek_const_object(SYMBOL *sym, Type *type, int implicit_ok)
{
    int    save = lptr;
    double v;
    Kind   vt;

    if ( !const_object_eligible(type, implicit_ok) || (sym->flags & ASSIGNED_ADDR) )
        return;
    if ( !type->isconstexpr && !const_init_ahead() )
        return;
    if ( constexpr(&v, &vt, 0) && !kind_is_floating(vt) && (rcmatch(';') || rcmatch(',')) )
        note_const_object(sym, type, v);
    lptr = save;
}

/* C 6.2.1: a parameter is in scope for the declarators after it in the same list, so
   `int f(int n, char buf[sizeof n])` is valid. Each list is its own level, so an inner
   name can shadow an outer parameter. The entries are dropped at the end of the list. */
int param_scope_depth;

static void remember_parameter(Type *param)
{
    SYMBOL *sym;
    int     saved;

    if ( param->name[0] == '\0' || param->kind == KIND_ELLIPSES )
        return;
    saved = ncmp;
    ncmp = saved + param_scope_depth;
    sym = addloc(param->name, param, ID_VARIABLE, param->kind, 0);
    ncmp = saved;
    if ( sym )
        sym->isassigned = 1;
}

Type *parse_parameter_list(Type *return_type)
{
    Type *func;
    Type *param;
    int   iskr = 0;
    SYMBOL *scope_mark = locptr;
    int   names_mark = stc_mark();

    needchar('(');

    if ( rcmatch(')') ) {
        cmatch(')');
        ext_check("empty-parameter-list", "removed-in-c23", "an empty parameter list");
        if ( c_c23 )
            warningfmt("empty-parameter-list", "an empty parameter list () is an unprototyped declaration; it was removed in C23, where () means (void)");
        func = CALLOC(1,sizeof(*func));
        func->kind = KIND_FUNC;
        func->size = 0;
        func->len = 1;
        /* () stays an old-style declaration with an unspecified parameter
           list (arbitrary number of parameters): real-world headers still
           forward-declare with () and define with named parameters later,
           and declfunc adopts the definition's parameters. It is diagnosed
           by the warning above and can be rejected with
           --reject=empty-parameter-list. */
        func->funcattrs.oldstyle = 1;
        func->return_type = return_type;
        func->parameters = array_init(free_type);
        parse_trailing_modifiers(func);
        return func;
    }

    func = CALLOC(1,sizeof(*func));
    func->kind = KIND_FUNC;
    func->size = 0;
    func->len = 1;        
    func->return_type = return_type;
    func->parameters = array_init(NULL);        
    
    param_scope_depth++;
    do {
        decl_saw_register = 0;
        if ( decl_in_type_name ) {
            /* `auto` is swallowed as a specifier, so a peek after a
               failed declaration would see the closing parenthesis.
               Reject it while it is still the next token. `register`
               is swallowed too, and decl_saw_register records a bare
               `(register)`. `register int` is a real parameter. */
            int kw = tk_peek_kw_at_lptr();

            if ( kw == KW_STATIC || kw == KW_EXTERN || kw == KW_TYPEDEF
                 || kw == KW_AUTO )
                errorfmt("a storage class is not permitted in a type name", 1);
        }
        {
            int saved_late = decl_allow_late_storage;

            /* `void f(int static x)` is not a storage class on the function. */
            decl_allow_late_storage = 0;
            param = dodeclare2(NULL, MODE_NONE); // STORAGE_AUTO);
            decl_allow_late_storage = saved_late;
        }

        if ( param == NULL && decl_in_type_name ) {
            /* `sizeof(char (*)(static))` is a type name. A storage class
               is not an identifier in that parameter list. `register`
               has already been swallowed; decl_saw_register is that case. */
            int kw = tk_peek_kw_at_lptr();

            if ( decl_saw_register
                 || kw == KW_STATIC || kw == KW_EXTERN || kw == KW_TYPEDEF
                 || kw == KW_REGISTER || kw == KW_AUTO )
                errorfmt("a storage class is not permitted in a type name", 1);
            errorfmt("a type is required for a parameter in a type name", 1);
        }

        if ( param == NULL ) {
            int kw = tk_peek_kw_at_lptr();

            /* `int f(static)` is not an identifier list. symname()
               would take the keyword as the parameter name. */
            if ( kw == KW_STATIC || kw == KW_EXTERN || kw == KW_TYPEDEF
                 || kw == KW_AUTO ) {
                errorfmt("a storage class is not permitted in a type name", 1);
                swallow(kw);
            }
            // KR Fake an argument
            if ( !iskr ) {
                ext_check("kr-definition", "removed-in-c23", "a K&R-style function definition");
                if ( c_c23 )
                    warningfmt("kr-definition", "A K&R-style function definition with an identifier list is obsolescent and was removed in C23; give the parameters types in the list");
            }
            iskr = 1;            
            param = CALLOC(1,sizeof(*param));
            *param = *type_int;  // Implicitly int
            if ( symname(param->name) == 0 ) {
                errorfmt("Illegal Argument Name: %s", 0, param->name);
                junk();
            }
        }
        
        // A void type by itself, no parameters. C2y (N3344): it takes no qualifier and no storage class.
        if ( param->kind == KIND_VOID ) {
            if ( param->isconst || param->isvolatile || decl_saw_register ) {
                errorfmt("The void of an empty parameter list cannot be qualified or have a storage class", 1);
            }
            break;
        }
        param = adjust_parameter(param);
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
    func->funcattrs.names = stc_take(names_mark, func->funcattrs.names);
    locptr = scope_mark;
    param_scope_depth--;
    parse_trailing_modifiers(func);

    if ( iskr ) {
        handle_kr_type_parameters(func);
    }

    return func;
}

Type *parse_decl_array(Type *base_type)
{
    Type *t;
    int32_t   len;

    needchar('[');
    /* C99 array parameter qualifiers: a[static 3], a[const] */
    while ( swallow(KW_STATIC) || swallow(KW_CONST) || swallow(KW_RESTRICT) || swallow(KW_VOLATILE) )
        ;
    
    if ( rcmatch(']')) {
        len = -1;
        needchar(']');
    } else if ( rcmatch('*')) {
        /* C2y: `[*]` unspecified bound in a type name (and, loosely, a
           parameter). Same len = -1 representation as `[]`; the guard
           below still rejects a definition with no dimension anywhere. */
        len = -1;
        needchar('*');
        needchar(']');
    } else {
        len = needsub(); // Swallows the ]
    }


    t = parse_decl_tail(base_type);
    if ( !decl_in_type_name && t->kind == KIND_ARRAY && t->len == -1 && len == -1 ) {
        UT_string *str;
                
        utstring_new(str);
        utstring_printf(str,"Must specify array dimension of type: ");
        type_describe(t,str);
        errorfmt("%s", 1, utstring_body(str));
        utstring_free(str);
    }
    return make_array(t,len);
}

Type *parse_decl_func(Type *base_type)
{
    if ( base_type->kind == KIND_FUNC ) {
        errorfmt("Can't define a function returning a function",1);
        return NULL;
    }
    if ( base_type->kind == KIND_ARRAY ) {
        errorfmt("Can't define a function returning an array",1);
        return NULL;
    }
    /* A struct (or union) return is kept as such: the caller passes a hidden
       result-buffer pointer, like long long does. */

    /* Each parameter is a declaration with attributes of its own, and
       dodeclare2 clears the pending set when it finishes one. Keep the
       function's: `static __attribute__((naked)) void f(void)`. */
    AttrBag mine = pending_attrs;
    attr_clear_pending();
    Type *func = parse_parameter_list(base_type);
    pending_attrs = mine;
    return func;
}


Type *parse_decl_tail(Type *base_type)
{    
    attr_parse_pending();
    if ( rcmatch('['))
        return parse_decl_array(base_type);
    if ( rcmatch('('))
        return parse_decl_func(base_type);
    return base_type;
}

static int is_typedef_name(const char *name)
{
    SYMBOL *ptr;

    for ( ptr = locptr - 1; ptr >= STARTLOC; ptr-- ) {
        if ( ptr->storage == TYPDEF && !ptr->out_of_scope && strcmp(ptr->name, name) == 0 )
            return 1;
    }
    for ( ptr = symtab; ptr != NULL; ptr = ptr->hh.next ) {
        if ( ptr->storage == TYPDEF && strcmp(ptr->name, name) == 0 )
            return 1;
    }
    return 0;
}

/* `int f(int (int))`: the parentheses hold a parameter list. symname() takes a keyword. */
static int type_word_ahead(void)
{
    switch ( tk_peek_kw_at_lptr() ) {
    case KW_CHAR: case KW_INT: case KW_SHORT: case KW_LONG: case KW_SIGNED: case KW_UNSIGNED:
    case KW_FLOAT: case KW_DOUBLE: case KW_FLOAT16: case KW_ACCUM: case KW_VOID: case KW_STRUCT:
    case KW_UNION: case KW_ENUM: case KW_CONST: case KW_VOLATILE:
        return 1;
    default:
        return 0;
    }
}

/* `int (a[3])`: the array was made before its element had a type */
static void size_nested_arrays(Type *type, Type *elem)
{
    if ( type == elem || type->kind != KIND_ARRAY )
        return;
    size_nested_arrays(type->ptr, elem);
    if ( type->len >= 0 )
        type->size = type->len * type->ptr->size;
}

static int typedef_ahead(void)
{
    Token *tok;

    return tk_peek_kind_at_lptr() == TK_IDENT && (tok = tk_peek(current_tokeniser, 0))->text
           && is_typedef_name(tok->text);
}

Type *parse_decl(char name[], Type *base_type)
{
    if ( rcmatch('(') ) {
        int open = lptr;

        needchar('(');
        /* C 6.7.6: a declarator may be parenthesised, `int (a)[3]` or `int (f)(int)`. A name that
           is not a typedef, alone in the parentheses, is that name. */
        if ( rcmatch('*') == 0 ) {
            char pname[NAMESIZE];
            int  save = lptr;

            /* `(int (static))` is still a type name, and `int f(int (static))`
               is still a declaration. symname() would take the keyword
               as the declarator. */
            if ( decl_in_type_name || param_scope_depth > 0 ) {
                int kw = tk_peek_kw_at_lptr();

                if ( kw == KW_STATIC || kw == KW_EXTERN || kw == KW_TYPEDEF
                     || kw == KW_AUTO
                     || (kw == KW_REGISTER && decl_in_type_name) ) {
                    errorfmt("a storage class is not permitted in a type name", 1);
                    swallow(kw);
                    cmatch(')');
                    return parse_decl_tail(base_type);
                }
            }
            if ( !type_word_ahead() && symname(pname) && !is_typedef_name(pname) && cmatch(')') ) {
                snprintf(name, NAMESIZE, "%s", pname);
                return parse_decl_tail(base_type);
            }
            lptr = save;
        }
        /* A parameter list starts with a type or is empty. Anything else is a declarator
           in parentheses: `(*f)`, `((a))`, `(f(int))`, `(a[3])`. */
        if ( rcmatch(')') || type_word_ahead() || tk_peek_kind_at_lptr() == TK_KEYWORD
             || tk_peek_kind_at_lptr() == TK_ELLIPSIS || typedef_ahead() ) {
            lptr = open;
            Type *function_type = parse_decl_func(base_type);
            if ( function_type != NULL ) 
                return function_type;
        } else {
            Type *stub = CALLOC(1,sizeof(*stub)); 
            Type *t = parse_decl(name, stub); 
            needchar(')');
            Type *tail = parse_decl_tail(base_type);
            *stub = *tail;
            if ( tail != base_type )        /* which the next declarator uses too */
                FREENULL(tail);
            size_nested_arrays(t, stub);
            return t;
        }
    }

    if ( ispointer(base_type) && swallow(KW_CONST)) {
        base_type->isconst = 1;
    } 
    if ( ispointer(base_type) ) {
        swallow(KW_VOLATILE);
    }

    if ( rcmatch('*')) {
        Type *ptr;
        needchar('*');
        if ( base_type == NULL ) {
            errorfmt("Pointer to what exactly?",1);
            junk();
            return NULL;
        }
        swallow(KW_RESTRICT);
        if ( swallow(KW_FAR_LONG))
            base_type->isfar = 1;
        ptr = make_pointer(base_type);
        parse_namespace(ptr);
        return parse_decl(name, ptr);
    }

    if ( decl_in_type_name ) {
        /* symname() accepts a keyword, so a storage class here would be
           taken as the declarator name and `(int static)1` would compile.
           A storage class belongs before the type of a compound literal.
           symname() is also what writes the trailing NUL. A type name has
           no declarator, so clear the buffer before the peek: an unwritten
           name is copied into the type. */
        int kw;

        name[0] = 0;
        kw = tk_peek_kw_at_lptr();

        if ( kw == KW_REGISTER && param_scope_depth > 0 ) {
            /* `sizeof(char (*)(int register))`: register is the
               parameter's storage class, not a declarator name. */
            decl_saw_register = 1;
            swallow(KW_REGISTER);
        } else if ( kw == KW_STATIC || kw == KW_EXTERN || kw == KW_TYPEDEF
                    || kw == KW_REGISTER || kw == KW_AUTO ) {
            errorfmt("a storage class is not permitted in a type name", 1);
            swallow(kw);
        }
    } else if ( param_scope_depth > 0
                && (tk_peek_kw_at_lptr() == KW_STATIC
                    || tk_peek_kw_at_lptr() == KW_EXTERN
                    || tk_peek_kw_at_lptr() == KW_TYPEDEF
                    || tk_peek_kw_at_lptr() == KW_AUTO) ) {
        /* `int f(int static)` would take the keyword as the name.
           `register` is not in that list: after the type word it is
           the name, as in `unsigned register`. */
        errorfmt("a storage class is not permitted in a type name", 1);
        swallow(tk_peek_kw_at_lptr());
    } else if ( symname(name) ) {
        // TODO, if we're casting then we shouldn't have a name
    } 
    
    return parse_decl_tail(base_type);
}

/** \brief Parse an expression as used for a cast or a sizeof operation
 */
/* An initialiser rewinds over a cast and parses it again, so one cast can
   arrive here more than once. The parse position says it is the same cast. */
void diagnose_incomplete_array_cast(Type *type)
{
    static int last_line = -1, last_lptr = -1;

    /* '{' starts a compound literal, not a cast operand. */
    if ( type && type->kind == KIND_ARRAY && type->len == -1 && !rcmatch('{') ) {
        if ( lineno == last_line && lptr == last_lptr )
            return;
        last_line = lineno;
        last_lptr = lptr;
        errorfmt("Cast to incomplete array type", 0);
    }
}

/* far, near, register and auto are ordinary names once an object has one of them:
   in an expression the word is then that object. Asked before the word is read, as
   the line it is on may be gone by the time the type turns out not to be one. */
static int specifier_word_object(void)
{
    static const struct { int kw; const char *name; } words[] = {
        { KW_FAR, "far" }, { KW_NEAR, "near" }, { KW_REGISTER, "register" }, { KW_AUTO, "auto" }
    };
    int kw = tk_peek_kw_at_lptr();

    for ( size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++ ) {
        if ( words[i].kw == kw ) {
            SYMBOL *ptr = find_visible(words[i].name);

            return ptr != NULL && ptr->storage != TYPDEF;
        }
    }
    return 0;
}

Type *parse_expr_type(void)
{
    int save_in_type_name = decl_in_type_name;
    Type *type;

    if ( specifier_word_object() )
        return NULL;
    decl_in_type_name = 1;
    {
        int saved_late = decl_allow_late_storage;

        decl_allow_late_storage = 0;
        type = dodeclare2(NULL, MODE_CAST);
        decl_allow_late_storage = saved_late;
    }
    decl_in_type_name = save_in_type_name;

    if ( type && strlen(type->name)) {
        warningfmt("invalid-cast-syntax","We're not expecting name '%s' with cast expression",type->name);
    }

    return type;
}

/* Name the image of an initialised local array or struct. Another block of the function
   can have a local of this name, and `f_a` with a `b` reads as `f` with an `a_b`. */
static void auto_image_name(char *buf, size_t size, const char *local)
{
    static struct image { char *name; struct image *next; } *used;
    struct image *u;
    int n = 0;

    snprintf(buf, size, "auto_%s_%s", currfn->name, local);
    for ( u = used; u != NULL; ) {
        if ( strcmp(u->name, buf) == 0 ) {
            snprintf(buf, size, "auto%d_%s_%s", ++n, currfn->name, local);
            u = used;
        } else {
            u = u->next;
        }
    }
    u = MALLOC(sizeof(*u));
    u->name = STRDUP(buf);
    u->next = used;
    used = u;
}

/** \brief Declare a local variableif we need to
 */
/* C2y selection headers (N3356): `if (int x = f(); x > 2)` and `if (int x = f())`. In header mode the
   declaration ends at `;` or, for the simple form, is left at the `)`. */
int     decl_header_mode;
int     decl_header_simple;
SYMBOL *decl_header_sym;

/* `leading`: register or auto was read in front of it */
Node *declare_local(int local_static, int leading)
{
    Type *type;
    Type *base_type = NULL;
    SYMBOL *sym;
    array *arr = array_init(NULL);

    decl_allow_late_storage = 1;
    decl_late_seen = 0;
    decl_strip_budget = decl_strip_storage ? 1 : 0;
    decl_leading_storage = local_static;
    decl_list_storage = 0;
    decl_implicit_int = local_static || leading;

    do {
        type = dodeclare2(&base_type, MODE_NONE);
        if ( decl_late_seen || decl_list_storage ) {
            int late = decl_late_seen ? decl_late_storage : decl_list_storage;
            int fresh = decl_late_seen;

            decl_late_seen = 0;
            if ( fresh ) {
                if ( decl_leading_storage )
                    errorfmt("more than one storage class in this declaration", 0);
                decl_leading_storage = 1;
                decl_list_storage = late;
            }
            if ( late == LSTATIC ) {
                local_static = 1;
            } else if ( late == TYPDEF && type != NULL && type->name[0] ) {
                SYMBOL *tsym;

                param_scope_depth++;
                tsym = addloc(type->name, type, ID_VARIABLE, type->kind, 0);
                param_scope_depth--;
                if ( tsym ) {
                    tsym->storage = TYPDEF;
                    tsym->isassigned = 1;
                }
                if ( cmatch(';') ) {
                    decl_allow_late_storage = 0;
                    return ast_compound(arr);
                }
                /* The comma stays for the do-while test. continue would
                   skip that test if the comma were already consumed. */
                continue;
            } else if ( late == EXTERNAL && type != NULL && type->name[0] ) {
                sym = addglb(type->name, type, ID_VARIABLE, type->kind, 0, EXTERNAL);
                sym->isassigned = 1;
                stc_declare(type->name, sym);
                if ( cmatch('=') )
                    errorfmt("a block-scope extern cannot have an initialiser", 0);
                array_add(arr, ast_decl(sym, NULL));
                if ( cmatch(';') ) {
                    decl_allow_late_storage = 0;
                    return array_len(arr) == 1 ? array_get_byindex(arr, 0) : ast_compound(arr);
                }
                continue;
            }
        }
        if ( type == NULL ) {
            decl_allow_late_storage = 0;
            return NULL;
        }
        /* `struct S { ... };` declares a tag and no object */
        if ( !decl_header_mode && type->name[0] == 0 && rcmatch(';') && array_len(arr) == 0 ) {
            needchar(';');
            return ast_compound(arr);
        }
        /* C2y (Slay Some Earthly Demons I): a function declared in a block takes no storage class but extern */
        if ( local_static && type->kind == KIND_FUNC ) {
            errorfmt("The function '%s' is declared static in a block; only extern is allowed there", 0, type->name);
        }
        if ( local_static ) {
            char  namebuf[NAMESIZE * 2 + 20];
            Node *init_node = NULL;
            /* The name is scoped to the BLOCK, so a function may declare
               several statics called the same thing in sibling or nested
               blocks. Keep the familiar st_<fn>_<name> for the first and
               number the rest, then record the source name in the alias stack
               (sym.c) so findstc resolves it innermost-first and it retires
               with its block. */
            snprintf(namebuf, sizeof(namebuf),"st_%s_%s", currfn->name, type->name);
            if ( findglb(namebuf) ) {
                int n = 1;
                do {
                    snprintf(namebuf, sizeof(namebuf),"st_%s_%s_%d",
                             currfn->name, type->name, n++);
                } while ( findglb(namebuf) );
            }
            int pending = debug_size_pending(type);

            sym = addglb(namebuf, type, ID_VARIABLE, type->kind, 0, LSTATIC);
            c_fn_local_statics = 1;      /* its data is written with the function */
            stc_declare(type->name, sym);
            if ( cmatch('=')) {
                sym->isassigned = 1;
                sym->initialised = 1;
                peek_const_object(sym, type, 1);
                initials(sym->name, type, &init_node);
            } else {
                sym->bss_section = STRDUP(get_section_name(sym->ctype->namespace, c_bss_section));
            }
            if ( pending ) {
                debug_write_symbol(sym);
            }
            array_add(arr, ast_decl(sym, init_node));
        } else {
            int size = type->size;

            if  ( size < 0 ) size = 0;

            declared += size;                        
            sym = addloc(type->name, type, ID_VARIABLE, type->kind, Zsp - declared);
            if ( cmatch('=')) {
                sym->isassigned = 1;
                sym->initialised = 1;
                if ( type->kind == KIND_STRUCT && !rcmatch('{') && !compound_literal_ahead() ) {
                    /* `struct S t = expr;`: copy of another struct, or a call
                       returning one */
                    Type *expr_type;
                    int   vconst;
                    zdouble val;
                    struct nodepair *pair = expression(&vconst, &val, &expr_type);

                    if ( expr_type && expr_type->kind != KIND_STRUCT
                         && !(pair->node && (pair->node->ast_type == AST_FUNC_CALL
                                             || pair->node->ast_type == AST_FUNCPTR_CALL)) )
                        errorfmt("Incompatible types when initialising a struct", 1);
                    else if ( expr_type )
                        check_struct_compat(type, expr_type, "Initialising");
                    array_add(arr, ast_decl(sym, pair->node));
                } else if ( type->kind == KIND_STRUCT || type->kind == KIND_ARRAY ) {
                    char newname[NAMESIZE * 2 + 20];
                    Node *init_node = NULL;

                    auto_image_name(newname, sizeof(newname), sym->name);
                    int alloc_size;
                    int prev_nonconst = init_nonconst;
                    init_nonconst = 1;
                    alloc_size = initials(newname, type, &init_node);
                    init_nonconst = prev_nonconst;

                    declared += (alloc_size - size);
                    if ( type->kind == KIND_ARRAY ) {
                        sym->offset.i -= (alloc_size -size);
                        sym->size += (alloc_size - size);
                    }
                    /* Walker plans the frame and emits the slot-copy via
                       AST_INIT_LIST. The static template under `newname`
                       is still emitted by initials() into the data
                       section so a copy-source exists if needed. */
                    array_add(arr, ast_decl(sym,
                        init_node ? init_node
                                  : ast_init_static(STRDUP(newname), alloc_size)));
                } else {
                    Type *expr_type;
                    int   vconst;
                    struct nodepair *pair;
                    zdouble val;
                    /* A scalar takes one value in braces (C99) and, since C23 (N2900), none:
                       `int n = {5};`, `int n = {};` (the empty list is zero of the type). */
                    int braced = cmatch('{');

                    if ( braced && cmatch('}') ) {
                        array_add(arr, ast_decl(sym, ast_cast(type, ast_literal(type_int, 0))));
                    } else {
                        pair = expression(&vconst, &val, &expr_type);
                        if ( wide_string_mismatch(type, pair->node) )
                            errorfmt("Cannot initialise a pointer from a wide string", 1);
                        if ( braced ) {
                            cmatch(',');
                            needchar('}');
                        }
                        if ( type->isbool && pair->node )
                            pair->node = ast_to_bool(pair->node);
                        pair->node = near_to_far(type, expr_type, pair->node);
                        if ( const_object_eligible(type, 1) && pair->node ) {
                            Node *folded = ast_fold_constants(pair->node);

                            if ( folded && folded->ast_type == AST_LITERAL && folded->type
                                 && !kind_is_floating(folded->type->kind) )
                                note_const_object(sym, type, (double)folded->zval);
                        }
                        array_add(arr, ast_decl(sym, pair->node));
                        if ( expr_type->kind == KIND_VOID ) {
                            warningfmt("void","Assigning from a void expression");
                        }
                        check_pointer_initialiser(type, expr_type, pair->node);
                        check_pointer_namespace(type, expr_type);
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
                    }
                }
            } else {
                array_add(arr, ast_decl(sym, NULL)); // TODO: init
            }
        }
    } while ( cmatch(','));
    if ( decl_header_mode ) {
        decl_header_sym = sym;
        decl_header_simple = !cmatch(';');
    } else
        needchar(';');
    return array_len(arr) == 1 ? array_get_byindex(arr,0) : ast_compound(arr);
}


/* Compound literals, `(type){ ... }`, are hidden locals. Their declaration has
   to run before the statement that uses them, so it is queued here and the
   statement parser puts it in front of that statement. */
static array *hoisted_decls;

array *hoist_take(void)
{
    array *a = hoisted_decls;
    hoisted_decls = NULL;
    return a;
}

void hoist_set(array *a)
{
    hoisted_decls = a;
}

/* A hidden scalar local for a value an expression has to use twice (`a ?: b`). It
   is declared ahead of the statement, like a compound literal. NULL outside a
   function. */
SYMBOL *declare_temp_local(Type *type)
{
    static int count;
    char    name[NAMESIZE];
    Type   *t;
    SYMBOL *sym;
    int     size;

    if ( currfn == NULL )
        return NULL;
    snprintf(name, sizeof(name), "__tmp_%d", count++);
    t = CALLOC(1, sizeof(*t));
    *t = *type;
    t->isconst = 0;
    t->isvolatile = 0;
    strcpy(t->name, name);
    size = t->size < 0 ? 0 : t->size;
    declared += size;
    sym = addloc(name, t, ID_VARIABLE, t->kind, Zsp - declared);
    sym->isassigned = 1;
    sym->initialised = 1;
    if ( hoisted_decls == NULL )
        hoisted_decls = array_init(NULL);
    array_add(hoisted_decls, ast_decl(sym, NULL));
    return sym;
}

/* The next token is the `{` of a compound literal of aggregate type `type`.
   Parses the initialiser into a hidden local and returns its symbol. */
/* A compound literal with static storage: any at file scope, and `(static T){...}` in a block. It is an
   anonymous static object whose data is written like a static's, after the initialiser that holds it. */
static SYMBOL *declare_static_compound_literal(Type *type)
{
    static int count;
    char    name[NAMESIZE];
    char    dropname[NAMESIZE * 2 + 20];
    Type   *t;
    SYMBOL *sym;
    Node   *init_node = NULL;
    int     saved_gltptr = gltptr, saved_glblab = glblab;
    unsigned char *saved_q = NULL;
    const char    *saved_section = get_current_section();
    OutCapture    *cap;
    char          *text;
    size_t         len;

    snprintf(name, sizeof(name), "__complit_s%d", count++);
    t = CALLOC(1, sizeof(*t));
    *t = *type;
    strcpy(t->name, name);
    if ( currfn )
        snprintf(dropname, sizeof(dropname), "st_%s_%s", currfn->name, name);
    else
        snprintf(dropname, sizeof(dropname), "%s", name);
    sym = addglb(dropname, t, ID_VARIABLE, t->kind, 0, LSTATIC);   /* static to this file: not exported */
    sym->isassigned = 1;
    sym->initialised = 1;
    if ( currfn && !unevaluated )
        c_fn_local_statics = 1;          /* its data is written with the function */

    /* initials() uses the string literal queue for its own strings; keep the ones the enclosing expression has
       queued, and the section it is writing in */
    if ( saved_gltptr > 0 ) {
        saved_q = malloc(saved_gltptr);
        memcpy(saved_q, glbq, saved_gltptr);
    }
    set_current_section("");             /* so the captured text names its own section */
    cap = outcapture_start();
    initials(sym->name, t, &init_node);
    text = outcapture_finish(cap, &len);
    gltptr = saved_gltptr;
    glblab = saved_glblab;
    if ( saved_q ) {
        memcpy(glbq, saved_q, saved_gltptr);
        free(saved_q);
    }
    set_current_section(saved_section);
    if ( unevaluated )
        free(text);                      /* only its type is wanted */
    else
        emit_static_data(text, len);
    return sym;
}

SYMBOL *declare_compound_literal(Type *type, int is_static)
{
    static int count;
    char    name[NAMESIZE];
    char    newname[NAMESIZE * 2 + 20];
    Type   *t;
    SYMBOL *sym;
    Node   *init_node = NULL;
    int     size, alloc_size;
    int     saved_gltptr = gltptr, saved_glblab = glblab;
    unsigned char *saved_q = NULL;

    if ( currfn == NULL || is_static )
        return declare_static_compound_literal(type);
    snprintf(name, sizeof(name), "__complit_%d", count++);
    t = CALLOC(1, sizeof(*t));
    *t = *type;
    t->isconst = 0;
    strcpy(t->name, name);

    size = t->size < 0 ? 0 : t->size;
    declared += size;
    sym = addloc(name, t, ID_VARIABLE, t->kind, Zsp - declared);
    sym->isassigned = 1;
    sym->initialised = 1;

    /* initials() uses the string literal queue for its own strings; keep the
       ones the enclosing expression has queued */
    if ( saved_gltptr > 0 ) {
        saved_q = malloc(saved_gltptr);
        memcpy(saved_q, glbq, saved_gltptr);
    }
    auto_image_name(newname, sizeof(newname), name);
    {
        int prev_nonconst = init_nonconst;
        init_nonconst = 1;
        alloc_size = initials(newname, t, &init_node);
        init_nonconst = prev_nonconst;
    }
    gltptr = saved_gltptr;
    glblab = saved_glblab;
    if ( saved_q ) {
        memcpy(glbq, saved_q, saved_gltptr);
        free(saved_q);
    }

    if ( unevaluated ) {
        /* Only its type is wanted (sizeof, typeof): reserve no frame space and run no initialiser. */
        declared -= size;
        if ( t->kind == KIND_ARRAY )
            sym->size += (alloc_size - size);
        return sym;
    }
    declared += (alloc_size - size);
    if ( t->kind == KIND_ARRAY ) {
        sym->offset.i -= (alloc_size - size);
        sym->size += (alloc_size - size);
    }
    if ( hoisted_decls == NULL )
        hoisted_decls = array_init(NULL);
    array_add(hoisted_decls, ast_decl(sym, init_node ? init_node
                                                     : ast_init_static(STRDUP(newname), alloc_size)));
    return sym;
}

/* C23 type inference: `auto x = expression;` in a block. The type is that of
   the initialiser, with arrays and functions decayed and the qualifiers
   dropped. Returns NULL, consuming nothing, if this is not that form. */
Node *declare_auto_local(void)
{
    char    name[NAMESIZE];
    int     save = lptr;
    int     vconst, size;
    zdouble val;
    Type   *expr_type, *t;
    struct nodepair *pair;
    SYMBOL *sym;

    if ( !c_c23 || symname(name) == 0 || !rcmatch('=') ) {
        lptr = save;
        return NULL;
    }
    needchar('=');
    pair = expression(&vconst, &val, &expr_type);
    if ( expr_type == NULL || expr_type->kind == KIND_VOID ) {
        errorfmt("Cannot infer the type of '%s' from this initialiser", 1, name);
        expr_type = type_int;
    }
    t = CALLOC(1, sizeof(*t));
    if ( expr_type->kind == KIND_ARRAY ) {
        *t = *make_pointer(expr_type->ptr);
    } else if ( expr_type->kind == KIND_FUNC ) {
        *t = *make_pointer(expr_type);
    } else {
        *t = *expr_type;
    }
    t->isconst = 0;
    t->isvolatile = 0;
    strcpy(t->name, name);

    size = t->size < 0 ? 0 : t->size;
    declared += size;
    sym = addloc(name, t, ID_VARIABLE, t->kind, Zsp - declared);
    sym->isassigned = 1;
    sym->initialised = 1;
    needchar(';');
    return ast_decl(sym, pair->node);
}

// Only called for globals
/* Q3b: emit an AST_DECL for a file-scope global, run it through the
   optimization pipeline, and (in --ast-print mode) print it. The
   data-section emit has already happened in the caller; this
   adds the AST view alongside. Skipped for EXTERNAL / TYPDEF / KIND_FUNC
   — those don't allocate data. */
static void emit_global_ast(SYMBOL *sym, Node *init)
{
    if (!sym) return;
    if (sym->ctype && sym->ctype->kind == KIND_FUNC) return;
    if (sym->storage != STATIK && sym->storage != LSTATIC) return;

    Node *decl = ast_decl(sym, init);
    decl = ast_opt_run(decl);
    if (c_verbose || c_ast_print || c_ast_print_types) {
        UT_string *output;
        utstring_new(output);
        utstring_printf(output, "; --- Global AST for %s ---\n", sym->name);
        print_ast(output, decl);
        utstring_printf(output, "\n");
        fprintf(stderr, "%s", utstring_body(output));
        utstring_free(output);
    }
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

Type *dodeclare(enum storage_type storage)
{
    Type  *base_type = NULL;
    SYMBOL *sym;
    decl_mode mode = MODE_NONE;
    int32_t    ataddress = -1;


    gen_emit_line(lineno);

    decl_allow_late_storage = 1;
    decl_late_seen = 0;
    decl_strip_budget = decl_strip_storage ? 1 : 0;
    decl_leading_storage = (storage != STATIK && !decl_strip_storage);
    if ( storage == LSTATIC || storage == EXTERNAL )
        decl_implicit_int = 1;

    if ( storage == TYPDEF ) mode = MODE_TYPEDEF;
    else if ( storage == EXTERNAL ) mode = MODE_EXTERN;
    else if ( storage == STATIK || storage == LSTATIC ) mode = MODE_TENTATIVE;


    if ( swallow(KW_AT)) {
        Kind valtype;
        double val;

        needchar('(');
        constexpr(&val,&valtype, 1);
        needchar(')');
        ataddress = val;
    }

    while ( 1 ) {
        Type *type = dodeclare2(&base_type, mode);
        char  drop_name[NAMESIZE * 2];
        int   alloc_size;

        if ( decl_late_seen ) {
            if ( decl_leading_storage && storage != (enum storage_type)decl_late_storage )
                errorfmt("more than one storage class in this declaration", 0);
            storage = (enum storage_type)decl_late_storage;
            if ( storage == TYPDEF ) mode = MODE_TYPEDEF;
            else if ( storage == EXTERNAL ) mode = MODE_EXTERN;
            else if ( storage == STATIK || storage == LSTATIC ) mode = MODE_TENTATIVE;
            decl_late_seen = 0;
            decl_leading_storage = 1;
        }
        
        if ( type == NULL ) {
            decl_allow_late_storage = 0;
            break;
        }

        blanks();
        if ( strlen(type->name) == 0 ) {
            // Struct defined
            needchar(';');
            return type;
        }

        // Main is __stdc
        if ( strcmp(type->name,"main") == 0 && type->kind == KIND_FUNC) {
            type->flags &= ~(SMALLC|FLOATINGDECL|CALLEE|FASTCALL|FASTCALL1);
        }

        if ( type->kind == KIND_FUNC && (type->flags & FASTCALL1) )
            check_fastcall1(type);

        if ( type->kind == KIND_FUNC && (type->flags & (FASTCALL|SMALLC|FASTCALL1)) == FASTCALL && array_len(type->parameters) > 1) {
            warningfmt("incorrect-function-declspec","Cannot define function '%s' as __z88dk_fastcall __stdc when it has more than 1 argument",type->name);
            type->flags ^= FASTCALL;
        }

        if ( rcmatch('{') && type->kind == KIND_FUNC) {
            declfunc(type, storage);
            return type;
        }

        // A file static sized by its initialiser gets its record once sized; other globals get theirs at the end of the file
        int pending = storage == LSTATIC && debug_size_pending(type);

        /* C2y (N3410): a block-scope `extern` takes the linkage of a visible earlier declaration of its
           name, but when a local of that name hides the file's static one, nothing visible gives it
           internal linkage: it is external, and the file also has it as static. */
        if ( infunc && storage == EXTERNAL ) {
            SYMBOL *prev = findglb(type->name);

            if ( prev && prev->storage == LSTATIC && findloc(type->name) )
                warningfmt("linkage-conflict", "'%s' declared extern here has external linkage, but the file declares it static", type->name);
        }

        /* A typedef in a block names a type for the rest of the block only. It is a scope entry,
           not an object: no frame space, no debug record. */
        if ( storage == TYPDEF && infunc ) {
            SYMBOL *tsym;

            param_scope_depth++;
            tsym = addloc(type->name, type, ID_VARIABLE, type->kind, 0);
            param_scope_depth--;
            if ( tsym ) {
                tsym->storage = TYPDEF;
                tsym->isassigned = 1;
            }
            if ( cmatch(';') )
                return type;
            needchar(',');
            continue;
        }

        check_extern_type(type);
        sym = addglb(type->name, type, ID_VARIABLE, type->kind, 0, storage);
        sym->isassigned = 1; // Assigned to 0
        if ( infunc && storage == EXTERNAL )
            stc_declare(type->name, sym);
     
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
        if ( cmatch(';')) {
             // Maybe not right
            sym->bss_section = STRDUP(get_section_name(sym->ctype->namespace, c_bss_section));
            if ( pending ) {
                debug_write_symbol(sym);
            }
            emit_global_ast(sym, NULL);     /* Q3b */
            return type;
        } else if ( cmatch(',')) {
            sym->bss_section = STRDUP(get_section_name(sym->ctype->namespace, c_bss_section));
            if ( pending ) {
                debug_write_symbol(sym);
            }
            emit_global_ast(sym, NULL);     /* Q3b */
            continue;
        }

        if ( type->kind == KIND_FUNC ) {
            errorfmt("Cannot initialise function '%s' to a constant", 1, type->name);
            junk();
            return type;
        }

        /* `int extern x = 1` in a block is parsed here, not in
           declare_local: the same-line scan hands it to dodeclare. */
        if ( infunc && storage == EXTERNAL ) {
            errorfmt("a block-scope extern cannot have an initialiser", 0);
            decl_allow_late_storage = 0;
            junk();
            return type;
        }
        needchar('=');
        sym->initialised = 1;
        /* Peek the initialiser: a constant integer makes the object usable in constant expressions (array sizes,
           static_assert); a const one does so implicitly when it is static (N3833) */
        peek_const_object(sym, type, storage == LSTATIC);
        /* Q3b: capture the init AST for file-scope globals so the
           optimization passes (fold, simplify, etc.) can rewrite it
           and `--ast-print` can render it. The data section still
           gets the bytes via `initials()` itself. */
        Node *global_init = NULL;
        alloc_size = initials(drop_name, type, &global_init);
        if ( pending ) {
            debug_write_symbol(sym);
        }

        if ( sym->flags & ASSIGNED_ADDR ) {
            // Copy from local to the supplied address
            gen_switch_section(c_init_section);
            copy_to_extern(drop_name, type->name, alloc_size);
        }

        emit_global_ast(sym, global_init);  /* Q3b */

        if ( cmatch(';')) {
            return type;
        }
        needchar(',');
    }
    return NULL;
}

/* The tag of an incomplete struct/union element type, through any array
   layers, or NULL when the element type is complete (or not a struct). */
static Type *incomplete_elem_tag(Type *type)
{
    while ( type && type->kind == KIND_ARRAY )
        type = type->ptr;
    if ( type && type->kind == KIND_STRUCT && type->tag && type->tag->weak )
        return type->tag;
    return NULL;
}

/* C2y (N3347): a file-scope tentative definition may name an incomplete
   type, but the type must be complete by the end of the translation unit.
   Called from main() after parsing, before dumpvars() sizes the statics. */
void check_tentative_definitions(void)
{
    SYMBOL *sym;

    for ( sym = symtab; sym != NULL; sym = sym->hh.next ) {
        Type *tag;
        if ( sym->storage != STATIK && sym->storage != LSTATIC )
            continue;
        if ( sym->ctype == NULL )
            continue;
        tag = incomplete_elem_tag(sym->ctype);
        if ( tag == NULL && sym->ctype->kind == KIND_ARRAY && sym->ctype->len == -1 && !sym->initialised ) {
            /* C 6.9.2: `int a[];`, never completed, has one element */
            Type *one = make_array(sym->ctype->ptr, 1);

            warningfmt("incomplete-array", "Array '%s' is assumed to have one element", sym->name);
            strcpy(one->name, sym->ctype->name);
            one->namespace = sym->ctype->namespace;
            sym->ctype = one;
        }
        if ( tag )
            errorfmt("tentative definition of '%s' has type '%s %s' that is never completed", 0, sym->name, tag->isstruct ? "struct" : "union", tag->name);
    }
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
Type *dodeclare2(Type **base_type, decl_mode mode)
{
    /* Take over attributes already collected for this declaration; anything
       parsed inside (e.g. parameters) gets its own set. */
    AttrBag outer = pending_attrs;
    Type *type;

    attr_clear_pending();
    type = dodeclare2_inner(base_type, mode);
    if ( type == NULL ) {
        /* Not a declaration: leave the attributes for whatever parses next */
        pending_attrs = outer;
        return NULL;
    }
    if ( type->kind == KIND_FUNC ) {
        attr_merge_into(type, &outer.t, outer.clear);
        attr_merge_into(type, &pending_attrs.t, pending_attrs.clear);
    } else if ( (outer.t.flags | pending_attrs.t.flags) & DEPRECATED ) {
        /* A deprecated object: the type may be shared, so give it its own copy */
        Type *copy = CALLOC(1, sizeof(*copy));
        *copy = *type;
        copy->flags |= DEPRECATED;
        copy->deprecated_msg = pending_attrs.t.deprecated_msg ? pending_attrs.t.deprecated_msg
                                                              : outer.t.deprecated_msg;
        type = copy;
    }
    attr_clear_pending();
    return type;
}

static Type *dodeclare2_inner(Type **base_type, decl_mode mode)
{
    char namebuf[NAMESIZE];
    Type *type;
    int   flags = 0;
    int isfar = 0;

    /* parse_decl() does not always write a name (a type name, or a
       function declarator that returns early). strcpy of this buffer
       must still stop. */
    namebuf[0] = 0;

    if ( base_type != NULL && *base_type != NULL ) {
        type = CALLOC(1,sizeof(*type));
        *type = **base_type;
    } else {
        attr_parse_pending();
        if ( swallow(KW_BANKED) ) isfar = 1;
        if ( (type = parse_type()) == NULL ) {
            return NULL;
        }
        if ( base_type )
            *base_type = type;
            
        /* `int const static x`: a qualifier or storage class may follow the type. */
        swallow_qualifiers(type);
        attr_parse_pending();
        // Parse for z88dk flags
        while (blanks(), rcmatch('_')) {
            if ( swallow(KW_LIB_LEGACY) ) {
                flags |= LIBRARY;
            } else if ( swallow(KW_CALLEE_LEGACY) ) {
                flags |= CALLEE;
            } else if ( swallow(KW_FASTCALL_LEGACY) ) {
                flags |= FASTCALL;
            } else if ( swallow(KW_SAVEFRAME_LEGACY) ) {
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

        /* Words after the address are the cell type, not the port name: `__sfr __at 0x12 unsigned long p;`.
           The port keeps its 8 or 16 bit access; the type words are skipped, as sccz80 does. */
        while ( swallow(KW_CONST) || swallow(KW_VOLATILE) || swallow(KW_UNSIGNED) || swallow(KW_SIGNED)
                || swallow(KW_CHAR) || swallow(KW_SHORT) || swallow(KW_INT) || swallow(KW_LONG) )
            ;

        if ( symname(type->name) == 0 ) 
            illname(type->name);
        return type;
    }

    if ( type->kind == KIND_STRUCT && rcmatch(';')) {        
        return type;
    }

    type = parse_decl(namebuf, type);

    if ( type != NULL ) {
        strcpy(type->name, namebuf);
    }

    if ( type->kind == KIND_FUNC ) {
        type->flags |= flags;
    } else if ( isfar ) {
        type->flags |= FARACC;
    }

    /* Validate that structs are not weak if we have an instance. A
       file-scope tentative definition (MODE_TENTATIVE, C2y N3347) may name
       an incomplete type: publish_struct_size() fills its size in when the
       tag is completed later, and check_tentative_definitions() diagnoses
       a tag that is still incomplete at end of file. */
    if ( type->kind == KIND_STRUCT ) {
        if ( type->tag->weak && mode == MODE_NONE ) {
            errorfmt("Cannot not declare an instance of incompletely defined struct '%s'",1,type->tag->name);
        }
        if ( type->size == -1 ) {
            type->size = type->len * type->tag->size;
        }
    }

#if 0
    // Issue 1103: We need to support fastcall for function pointers
    if ( ispointer(type) && type->ptr->kind == KIND_FUNC ) {
        /* Function pointers, fastcall isn't valid */
        if ( type->ptr->flags & FASTCALL ) {
            warningfmt("invalid-function-declspec","FASTCALL is not a valid modifier for function pointers");
            type->ptr->flags &= ~FASTCALL;
        }
    }
#endif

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

    if ( c_use_r2l_calling_convention == NO ) {
        type->flags |= SMALLC;
        type->flags &= ~FLOATINGDECL;
    }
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
  
    if ( symname(sname) == 0 ) {
        junk();
        return;
    }
    needchar('(');

    func = CALLOC(1,sizeof(*func));    
    func->kind = KIND_FUNC;
    func->size = 0;
    func->len = 1;        
    func->return_type = type_int;
    strcpy(func->name, sname);
    func->parameters = array_init(NULL);       

    while ( cmatch(')') == 0 ) {
        /* Check for a type, we may have an implicit int function return */
        int saved_late = decl_allow_late_storage;
        Type *param;

        decl_allow_late_storage = 0;
        param = parse_type();
        decl_allow_late_storage = saved_late;

        if ( param != NULL ) {
            param = dodeclare2(&param, MODE_NONE);
        } else {
            param = make_type(KIND_INT, NULL);
            if ( symname(param->name) == 0 ) {
                errorfmt("Illegal Argument Name: %s", 0, param->name);
                junk();
            }
        }

        param = adjust_parameter(param);

        if ( check_existing_parameter(func, param) == 0 ) 
            array_add(func->parameters, param);
    
        if (tk_peek_kind_at_lptr() != TK_RPAREN && cmatch(',') == 0) {
            warningfmt("syntax","Expected ','");
        }
    }
    parse_trailing_modifiers(func);
    // Main is __stdc
    if ( strcmp(func->name,"main") == 0 ) {
        func->flags &= ~(SMALLC|FLOATINGDECL|CALLEE|FASTCALL);
    }
    handle_kr_type_parameters(func);
    // And start the function
    declfunc(func, STATIK);
}

static void handle_kr_type_parameters(Type *func)
{
    Type  *param;
    Type  *base_type = NULL;
    SYMBOL *scope_mark = locptr;
    int    names_mark = stc_mark();

    /* A declaration sees the ones before it: `char buf[sizeof n];` after `int n;` */
    param_scope_depth++;
    while ( !rcmatch('{')) {
        int    i;
        int    saved_late = decl_allow_late_storage;

        decl_allow_late_storage = 0;
        param = dodeclare2(&base_type, MODE_NONE);
        decl_allow_late_storage = saved_late;
        if ( param == NULL ) {
            break;
        }
        param = adjust_parameter(param);
        for ( i = 0; i < array_len(func->parameters); i++ ) {
            Type *existing = array_get_byindex(func->parameters,i);
            if ( strcmp( existing->name, param->name) == 0 ) {
                // Found the argument
                *existing = *param;
                remember_parameter(existing);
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
        }
    }
    func->funcattrs.names = stc_take(names_mark, func->funcattrs.names);
    locptr = scope_mark;
    param_scope_depth--;
}

void flags_describe(Type *type, int32_t flags, UT_string *output)
{
    if ( flags & SDCCDECL ) {
        utstring_printf(output,"__z88dk_sdccdecl ");
    }
    if ( (flags & SMALLC) == SMALLC && (flags & FLOATINGDECL) == 0) {
        utstring_printf(output,"__smallc ");
    }
    if ( (flags & SMALLC) == 0 && (flags & FLOATINGDECL) == 0) {
        utstring_printf(output,"__stdc ");
    }
    if ( flags & FASTCALL ) {
        utstring_printf(output, (flags & FASTCALL1) ? "__z88dk_fastcall(1) " : "__z88dk_fastcall ");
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

    if ( flags & SHORTCALL_HL ) {
        utstring_printf(output,"__z88dk_shortcall_hl ");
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

    if ( type->isconst ) {
        utstring_printf(output,"const ");
    }

    if ( type->isvolatile ) {
        utstring_printf(output,"volatile ");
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
        break;
    case KIND_CPTR:
        utstring_printf(output,"*__far ");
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
        if ( t1->tag != t2->tag && !tags_compatible(t1->tag, t2->tag) )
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

/* A static function with one parameter whose every reference in the file is a
   call after its definition takes the argument in HL (DEHL for a long), as
   __z88dk_fastcall does: nothing else can see its convention, so the push, the
   caller's pop and the callee's stack read go (auto-fastcall). */
static void auto_fastcall(SYMBOL *fn, Type *functype, int storage)
{
    const uint32_t conv = FASTCALL | CALLEE | NAKED | CRITICAL | INTERRUPT | SDCCCALL1
                        | SDCCDECL | SHORTCALL | SHORTCALL_HL | BANKED | HL_CALL
                        | FLOATINGDECL | LIBRARY | ASSIGNED_ADDR | SAVEFRAME;
    if (opt_disabled("auto-fastcall")) return;
    /* Not under -debug (as ADR 0030 keeps DSE and loop reversal out): a
       breakpoint on a function's first line stops before the entry stores the
       register argument, and the debug info only describes the parameter's
       stack home, so the debugger cannot read it (debuginfo brkline). */
    if (c_debug_adb_defc) return;
    if (storage != LSTATIC || !use_scan_done()) return;
    if (fn->prior_refs != 0) return;
    if (use_total(fn->name) != use_calls(fn->name) || use_asm(fn->name)) return;
    if ((functype->flags | fn->flags | fn->ctype->flags) & conv) return;
    if (functype->funcattrs.hasva || functype->funcattrs.oldstyle) return;
    int np = functype->parameters ? (int)array_len(functype->parameters) : 0;
    if (np != 1 && np != 2) return;
    if (fn->ctype->parameters && (int)array_len(fn->ctype->parameters) != np) return;
    if (functype->return_type->kind == KIND_LONGLONG) return;
    uint32_t add = FASTCALL;
    if (np == 1) {
        Type *arg = array_get_byindex(functype->parameters, 0);
        if (kind_is_floating(arg->kind) || arg->kind == KIND_STRUCT
            || arg->kind == KIND_LONGLONG || arg->kind == KIND_ELLIPSES)
            return;
        if (arg->size != 1 && arg->size != 2 && arg->size != 4) return;
    } else {
        /* Two parameters: __z88dk_fastcall(1), the first in DE. On by default
           since ADR 0157 cleared its last loss (maskbench); the back-out keeps
           the stack form where the registers do not pay (ADR 0155).
           --opt-disable=auto-fastcall1 turns it off. */
        if (opt_disabled("auto-fastcall1")) return;
        if (!fastcall1_param_ok(array_get_byindex(functype->parameters, 0))
            || !fastcall1_param_ok(array_get_byindex(functype->parameters, 1))
            || functype->return_type->kind == KIND_STRUCT)
            return;
        add |= FASTCALL1;
        fn->auto_fc1 = 1;
    }
    functype->flags |= add;
    fn->ctype->flags |= add;
    fn->flags |= add;
}


static void declfunc(Type *functype, enum storage_type storage)
{
    int where;


    currfn = findglb(functype->name);
    if ( currfn != NULL ) currfn->refs--;       /* the definition is not a use */
    
    if ( currfn != NULL ) {
        if ( currfn->func_defined ) {
            errorfmt("Function '%s' was already defined at %s", 1, functype->name, currfn->declared_location);
            junk();
            return;
        }
        if ( storage == LSTATIC && currfn->storage != LSTATIC) {
            errorfmt("Static declaration of '%s' follows non-static declaration at %s",1,functype->name, currfn->declared_location);
        }
        if ( type_matches(currfn->ctype, functype) == 0 ) {
            UT_string *output;

            utstring_new(output);

            utstring_printf(output,"Definition of '%s': ", functype->name);
            type_describe(functype, output);
            utstring_printf(output," - does not match declaration at %s : ",currfn->declared_location);
            type_describe(currfn->ctype, output);            
            errorfmt("%s",0,utstring_body(output));
            utstring_free(output);
            if ( currfn->ctype->kind != KIND_FUNC ) {
                currfn = NULL;
                return;
            }
        }
        // Take the prototype flags
        currfn->flags = functype->flags = (functype->flags & ~(SMALLC)) | currfn->ctype->flags;
        /* __naked may appear only on the definition; the IR reads the prototype's ctype */
        /* so may pure/const: the definition's attribute holds whichever Type the symbol keeps */
        currfn->ctype->flags |= functype->flags & (NAKED | PUREATTR);
        if ( currfn->ctype->funcattrs.params_offset ) 
            functype->funcattrs.params_offset = currfn->ctype->funcattrs.params_offset;
        functype->funcattrs.shortcall_rst = currfn->ctype->funcattrs.shortcall_rst;
        functype->funcattrs.shortcall_value = currfn->ctype->funcattrs.shortcall_value;
        if (currfn->storage == EXTERNAL)
            currfn->storage = STATIK;
        // currfn keeps the prototype's Type, but loctab is populated
        // from the definition's parameter names below. Adopt the
        // definition's names so name-based lookups against loctab
        // (e.g. ir_build's param mapping via findloc) resolve.
        if ( currfn->ctype != functype
             && currfn->ctype->parameters && functype->parameters
             && array_len(currfn->ctype->parameters) == array_len(functype->parameters) ) {
            int i;
            for ( i = 0; i < array_len(functype->parameters); i++ ) {
                Type *pp = array_get_byindex(currfn->ctype->parameters, i);
                Type *dp = array_get_byindex(functype->parameters, i);
                if ( pp && dp )
                    snprintf(pp->name, sizeof(pp->name), "%s", dp->name);
            }
        } else if ( currfn->ctype != functype
                    && functype->parameters
                    && array_len(functype->parameters) > 0
                    && ( currfn->ctype->funcattrs.oldstyle
                         || !currfn->ctype->parameters
                         || array_len(currfn->ctype->parameters) == 0 ) ) {
            /* Empty-paren / unspecified-args prototype (`extern T f();`)
               followed by a definition that names its parameters (K&R or
               ANSI): adopt the definition's full parameter list. loctab is
               populated from the definition's params below, but ir_build
               iterates currfn->ctype->parameters — left as the prototype's
               empty list, every parameter read in the body bails as an
               unknown local. */
            currfn->ctype->parameters       = functype->parameters;
            currfn->ctype->funcattrs.oldstyle = functype->funcattrs.oldstyle;
        }
        debug_write_symbol(currfn);
    } else {
        currfn = addglb(functype->name, functype, ID_VARIABLE, functype->kind, 0, storage);
        currfn->flags = functype->flags;
    }
    currfn->prior_refs = currfn->refs;      /* uses before the definition began */
    currfn->func_defined = 1; 
    auto_fastcall(currfn, functype, storage);
    

    // Reset all local variables
    locptr = STARTLOC;
    stc_reset();          /* and the block-scoped local-static aliases */
    stc_give(functype->funcattrs.names);
    c_fn_local_statics = 0;
    // Setup local variables
    int deferred_fn = storage == LSTATIC && !c_debug_adb_defc
                      && !c_ast_print && !c_ast_print_types
                      && !opt_disabled("inline");
    if (deferred_fn) defer_begin();
    gen_switch_section(currfn->flags & NONBANKED ? c_home_section : c_code_section);
    


    infunc = 1; /* In a function for sure! */
    
    where = c_params_offset + currfn->ctype->funcattrs.params_offset;

    /* If we use frame pointer we preserve previous framepointer on entry
        * to each function
        */
    if ( (c_framepointer_is_ix != -1 || c_debug_entry_points || (currfn->ctype->flags & SAVEFRAME )) &&
            (currfn->ctype->flags & NAKED) == 0)
        where += 2;

    if ( functype->flags & INTERRUPT ) {
        where += zinterruptoffset(currfn);
    } else if ( (functype->flags & (CRITICAL|NAKED)) == CRITICAL ) {
        where += zcriticaloffset();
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
                /* C23: an unnamed parameter still takes its stack slot */
                snprintf(ptype->name, sizeof(ptype->name), "__unnamed_param_%d", i);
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
                snprintf(ptype->name, sizeof(ptype->name), "__unnamed_param_%d", i);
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
    col(); /* print function name */
    if (dopref(currfn) == NO) {
        nl();
        GlobalPrefix(); outname(currfn->name, YES); nl();
        prefix();
        outname(currfn->name, YES);
        col();
        // And now the clang version
        nl();
        GlobalPrefix(); outstr("__"); outname(currfn->name, YES); ;nl();
        prefix();
        outstr("__");
        outname(currfn->name, YES);
        col();
    }
    nl();
    reset_namespace();
        
    
   

    /* Fastcall param-offset COMPUTATION: the IR reads these param slot
       offsets, so this runs unconditionally. */
    if (array_len(functype->parameters) && (functype->flags & (FASTCALL|NAKED)) == FASTCALL ) {
        Type *fastarg = array_get_byindex(functype->parameters,array_len(functype->parameters) - 1);
        int   adjust = ( fastarg->size == 1 || fastarg->size == 2
                       || kind_is_floating(fastarg->kind)
                       || fastarg->size == 3 || fastarg->size == 4
                       || fastarg->kind == KIND_LONGLONG );
        if ( adjust ) {
            SYMBOL *ptr = findloc(fastarg->name);
            int     i;

            if ( ptr ) {
                ptr->offset.i = -get_parameter_size(functype,fastarg);
                where += 2;
            } else {
                errorfmt("Something has gone very wrong, can't find parameter <%s>\n",1,fastarg->name);
            }
            /* __z88dk_fastcall(1): the param before it arrives in DE and is
               pushed at entry next to it. */
            if ( (functype->flags & FASTCALL1) && array_len(functype->parameters) == 2 ) {
                Type   *dearg = array_get_byindex(functype->parameters, 0);
                SYMBOL *dptr = findloc(dearg->name);
                if ( dptr ) {
                    dptr->offset.i = -get_parameter_size(functype,fastarg)
                                     - get_parameter_size(functype,dearg);
                    where += 2;
                }
            }

            if ( (functype->flags & SMALLC) && !(functype->flags & FASTCALL1) ) {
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

    stackargs = where;
    lastst = STEXP;
    struct nodepair *pair;
    /* The body writes no code yet, only the data it declares. That goes before the code, but in the same section
       it would be run, so it goes after it. */
    const char *fn_section = get_current_section();
    OutCapture *cap = outcapture_start();
    char       *fn_data;
    size_t      fn_data_len;
    {
        pair = statement();
        fn_data = outcapture_finish(cap, &fn_data_len);
        if (strcmp(fn_section, c_rodata_section) != 0 && strcmp(fn_section, c_data_section) != 0) {
            outbytes(fn_data, fn_data_len);
            fn_data_len = 0;
        }
        /* C99 5.1.2.2.3: reaching the } that ends main returns 0. Do not
           append that return when every path already leaves, including a
           constant condition. Folded conditions are dropped later: a
           return that becomes unconditional nulls the trailing return. */
        if (pair && pair->node && strcmp(functype->name, "main") == 0
            && functype->return_type && functype->return_type->kind == KIND_INT
            && (functype->flags & (NAKED | NORETURN)) == 0
            && !ast_stmt_exits(pair->node)) {
            array *body = array_init(NULL);
            array_add(body, pair->node);
            array_add(body, ast_return(ast_literal_int(functype->return_type, 0), functype->return_type));
            pair->node = ast_compound(body);
            pair->i = STRETURN;
        }
        /* Run the AST optimization passes (constant folding, algebraic
           simplification, dead-code elimination). Self-contained;
           ast_opt.c documents the chain. */
        if (pair) {
            pair->node = ast_opt_run(pair->node);
        }
        if ( c_verbose || c_ast_print || c_ast_print_types ) {
            UT_string *output;
            utstring_new(output);
            utstring_printf(output, "; --- AST for %s ---\n",
                            currfn ? currfn->name : "(unknown)");
            print_ast(output, pair->node);
            utstring_printf(output, "\n");
            fprintf(stderr, "%s", utstring_body(output));
            utstring_free(output);
        }
        if (!c_ast_print && !c_ast_print_types) {
            /* IR is the only codegen path. A translation failure is fatal
               (no walker fallback) — every build_fail precedes emission, so
               nothing partial has been written. Hard failure surfaces the
               unsupported construct instead of silently degrading. */
            extern int ir_generate_code(Node *, SYMBOL *);
            if (ir_generate_code(pair->node, currfn) != 0) {
                errorfmt("80cc: cannot translate '%s' to IR — unsupported "
                         "construct\n", 1,
                         currfn && currfn->name[0] ? currfn->name : "<function>");
                exit(1);
            }
        }
        /* --ast-print / --ast-print-types: skip codegen entirely.
           The function epilogue below still runs, so the asm file
           has function labels + prologue/epilogue but no body —
           the intended validation mode. */
    }
    /* The IR emits the full epilogue (frame teardown + ret) on every exit
       path, fall-through included, so no leave is emitted here. Keep the
       missing-return diagnostic for a non-void function that runs off the end. */
    if (pair->i != STRETURN && (functype->flags & NAKED) == 0
        && functype->return_type->kind != KIND_VOID && lastst != STASM) {
        warningfmt("return-type","Control reaches end of non-void function");
    }
    goto_cleanup();
    function_appendix(currfn);
    if (fn_data_len) {
        gen_switch_section(fn_section);
        outbytes(fn_data, fn_data_len);
    }
    free(fn_data);
    if (deferred_fn) defer_end(currfn);

    Zsp = 0;
    infunc = 0; /* not in fn. any more */
    current_block = 0;
    /* Body setup re-adds these parameters above STARTLOC, and the next
       declarator — a prototype, or `T x` at file scope — is parsed before
       the next body setup. Drop them so the name cannot hide a typedef.
       The alias stack is the same lifetime as the locals. */
    locptr = STARTLOC;
    stc_reset();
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

static void parse_namespace(Type *type)
{
    namespace *ns;
    LL_FOREACH(namespaces, ns) {
        if (amatch(ns->name)) {
            type->namespace = ns->name;
            return;
        }
    }
}

/* Warn if a pointer of type `from` becomes one of type `to` without a cast. An assignment has its own check. */
void check_pointer_conversion(const char *what, Type *to, Type *from)
{
    UT_string *str;

    if ( to == NULL || from == NULL || !ispointer(to) || to->ptr == NULL )
        return;
    if ( from->kind == KIND_FUNC )
        from = make_pointer(from);
    else if ( from->kind == KIND_ARRAY && from->ptr )
        from = make_pointer(from->ptr);
    if ( !ispointer(from) || from->ptr == NULL || type_matches_pointer(to, from) )
        return;
    utstring_new(str);
    utstring_printf(str, "%s type: ", what);
    type_describe(from, str);
    utstring_printf(str, " to ");
    type_describe(to, str);
    warningfmt("incompatible-pointer-types", "%s", utstring_body(str));
    utstring_free(str);
}

/* The same for an initialiser. A string literal can initialise a pointer to any character type. */
void check_pointer_initialiser(Type *to, Type *from, Node *value)
{
    if ( value && value->ast_type == AST_STR_LIT && from && ispointer(from) && from->ptr && from->ptr->kind == KIND_CHAR
         && ispointer(to) && to->ptr && to->ptr->kind == KIND_CHAR )
        return;
    check_pointer_conversion("Initialising", to, from);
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
