/*
 *      Small C+ Compiler
 *
 *      Routines for symbol hashing etc
 *
 *      $Id: sym.c,v 1.3 2004-03-26 22:06:09 denniz Exp $
 */

#include "ccdefs.h"

static void initialise_sym(SYMBOL *ptr, char *sname, enum ident_type id, Kind kind, enum storage_type storage);




/* ---- Use counts from a scan of the preprocessed text (ADR 0144) ----------
   Whether a `static` function may be dropped after its calls are inlined, and
   whether it has exactly one call, are questions about the whole file. The
   parser only reaches the callers after the function is built, so the answer
   comes from a scan of the preprocessed text taken before parsing. For every
   identifier it counts the occurrences, and those followed by `(`. A name that
   starts with `_` also credits the name without it: inline assembly refers to
   a C function as `_name`, and that string or `#asm` line is the only use the
   parser never sees. When the text cannot be read (a pipe) nothing is known. */
typedef struct UseCount {
    char *name;
    int   total, calls, asmref;
    UT_hash_handle hh;
} UseCount;

static UseCount *use_tab;
static int       use_done;

static UseCount *use_get(const char *s, size_t n, int create)
{
    UseCount *u;
    char      buf[256];

    if (n == 0 || n >= sizeof buf) return NULL;
    memcpy(buf, s, n);
    buf[n] = 0;
    HASH_FIND_STR(use_tab, buf, u);
    if (!u && create) {
        u = calloc(1, sizeof *u);
        u->name = strdup(buf);
        HASH_ADD_KEYPTR(hh, use_tab, u->name, strlen(u->name), u);
    }
    return u;
}

static void use_clear(void)
{
    UseCount *u, *tmp;

    HASH_ITER(hh, use_tab, u, tmp) {
        HASH_DEL(use_tab, u);
        free(u->name);
        free(u);
    }
    use_done = 0;
}

void use_prescan(FILE *fp)
{
    long   pos, size;
    char  *buf;
    size_t got, i;
    int    bol = 1;

    use_clear();
    if (!fp || (pos = ftell(fp)) < 0 || fseek(fp, 0, SEEK_END) != 0) return;
    size = ftell(fp);
    if (size <= 0 || size > (16L << 20) || fseek(fp, 0, SEEK_SET) != 0) {
        fseek(fp, pos, SEEK_SET);
        return;
    }
    buf = malloc((size_t)size + 1);
    got = buf ? fread(buf, 1, (size_t)size, fp) : 0;
    fseek(fp, pos, SEEK_SET);
    if (!buf) return;
    for (i = 0; i < got; i++) {
        unsigned char c = (unsigned char)buf[i];

        if (c == '\n') { bol = 1; continue; }
        if (c == ' ' || c == '\t' || c == '\r') continue;
        if (bol && c == '#') {                 /* line marker, pragma, #asm */
            while (i < got && buf[i] != '\n') i++;
            bol = 1;
            continue;
        }
        bol = 0;
        if (c == '"' || c == '\'') {           /* only `_name` can matter here */
            char q = (char)c;
            for (i++; i < got && buf[i] != q && buf[i] != '\n'; i++) {
                if (buf[i] == '\\') { i++; continue; }
                if (buf[i] == '_' && (i == 0 || !(isalnum((unsigned char)buf[i - 1])
                                                  || buf[i - 1] == '_'))) {
                    size_t b = i + 1, e = b;
                    while (e < got && (isalnum((unsigned char)buf[e]) || buf[e] == '_')) e++;
                    UseCount *u = use_get(buf + b, e - b, 1);
                    if (u) u->asmref++;
                }
            }
            continue;
        }
        if (isalpha(c) || c == '_') {
            size_t b = i, j;
            UseCount *u;

            while (i < got && (isalnum((unsigned char)buf[i]) || buf[i] == '_')) i++;
            u = use_get(buf + b, i - b, 1);
            j = i;
            while (j < got && (buf[j] == ' ' || buf[j] == '\t')) j++;
            if (u) {
                u->total++;
                if (j < got && buf[j] == '(') u->calls++;
            }
            if (buf[b] == '_' && i - b > 1 && (u = use_get(buf + b + 1, i - b - 1, 1)))
                u->asmref++;
            i--;
        }
    }
    free(buf);
    use_done = 1;
}

int use_scan_done(void) { return use_done; }

int use_total(const char *name)
{
    UseCount *u = use_get(name, strlen(name), 0);
    return u ? u->total : 0;
}

int use_calls(const char *name)
{
    UseCount *u = use_get(name, strlen(name), 0);
    return u ? u->calls : 0;
}

int use_asm(const char *name)
{
    UseCount *u = use_get(name, strlen(name), 0);
    return u ? u->asmref : 0;
}

/* Names scoped to a block that are not automatics: local statics, enumerators,
 * enum tags, and a block `extern`, which names the file-scope object even where
 * an automatic of an outer block has the same name.
 *
 * The STORAGE of a `static` local is a global (LSTATIC, named
 * st_<fn>_<name>), but C scopes its NAME to the block it is declared in — so
 * one function may legally declare several with the same name in sibling or
 * nested blocks, and an inner one shadows an outer one. Deriving the global
 * name from (function, source name) alone cannot express that: the second
 * declaration collided and the compiler rejected valid code with
 * "Symbol st_main_v is already defined".
 *
 * So the mangled name is made unique per DECLARATION (declare_local appends a
 * counter on collision) and the source name is resolved through this alias
 * stack instead. It mirrors the automatic-local stack exactly: entries are
 * pushed in declaration order and searched backwards, so the innermost
 * declaration wins, and each records the COMPOUND LEVEL (`ncmp`) it was declared
 * at so sym_leave_scope can retire it with its block — which is why the two
 * existing scope-exit call sites need no change.
 *
 * The level, not `locptr`, is the scope key: a block that declares no
 * automatics does not advance locptr, so three nested blocks would share one
 * marker and leaving the innermost would retire all three. Both scope-exit
 * sites decrement ncmp BEFORE calling sym_leave_scope, so on entry here ncmp is
 * the ENCLOSING level and anything deeper than it is going out of scope.
 */
typedef struct {
    char    name[NAMESIZE];  /* the name as written in the source */
    SYMBOL *sym;             /* what it names */
    int     level;           /* ncmp when declared — the scope key */
    char    is_tag;          /* an enum tag: a name space of its own */
    char    out_of_scope;
} StcAlias;

static StcAlias *stc_alias;
static int       n_stc_alias, max_stc_alias;

/* Called when a new function body starts, alongside `locptr = STARTLOC`. */
void stc_reset(void)
{
    n_stc_alias = 0;
}

/* The tags and enumerators of a parameter list: hidden when it ends, and in scope again in the
   body if it is a function definition's. */
struct scope_names {
    int      n;
    StcAlias a[];
};

int stc_mark(void)
{
    return n_stc_alias;
}

struct scope_names *stc_take(int mark, struct scope_names *into)
{
    int had = into ? into->n : 0, n = n_stc_alias - mark;

    if (n <= 0)
        return into;
    into = REALLOC(into, sizeof(*into) + (had + n) * sizeof(StcAlias));
    memcpy(into->a + had, stc_alias + mark, n * sizeof(StcAlias));
    into->n = had + n;
    n_stc_alias = mark;
    return into;
}

static void stc_push(const char *sname, SYMBOL *sym, int is_tag)
{
    if (n_stc_alias >= max_stc_alias) {
        max_stc_alias = max_stc_alias ? max_stc_alias * 2 : 64;
        stc_alias = REALLOC(stc_alias, max_stc_alias * sizeof(*stc_alias));
    }
    StcAlias *a = &stc_alias[n_stc_alias++];
    snprintf(a->name, sizeof(a->name), "%s", sname);
    a->sym = sym;
    a->level = ncmp;
    a->is_tag = is_tag;
    a->out_of_scope = 0;
}

void stc_give(const struct scope_names *names)
{
    for (int i = 0; names && i < names->n; i++) {
        stc_push(names->a[i].name, names->a[i].sym, names->a[i].is_tag);
        stc_alias[n_stc_alias - 1].level = names->a[i].level;
    }
}

/* The innermost in-scope entry for a name, or NULL. */
static StcAlias *stc_find(const char *sname, int is_tag)
{
    for (int i = n_stc_alias - 1; i >= 0; i--)
        if (!stc_alias[i].out_of_scope && stc_alias[i].is_tag == is_tag
            && strcmp(stc_alias[i].name, sname) == 0)
            return &stc_alias[i];
    return NULL;
}

/* Record that `sname` in the current block refers to `sym`. */
void stc_declare(const char *sname, SYMBOL *sym)
{
    stc_push(sname, sym, 0);
}

/* A symbol that only the current block sees: an enumerator, or an enum tag. */
SYMBOL *stc_new_symbol(const char *sname, Type *type, enum ident_type id, Kind kind, int is_tag)
{
    SYMBOL *sym = CALLOC(1, sizeof(*sym));

    initialise_sym(sym, (char *)sname, id, kind, LSTATIC);
    sym->ctype = type;
    sym->level = ncmp;
    sym->scope_block = current_block;
    stc_push(sname, sym, is_tag);
    return sym;
}

/* The enum tag a block declares under this name. `here` asks for the current
   block only. */
SYMBOL *stc_find_tag(const char *sname, int here)
{
    StcAlias *a = stc_find(sname, 1);

    return a && (!here || a->level == ncmp) ? a->sym : NULL;
}

/* The enumerator the current block already declares under this name. */
SYMBOL *stc_find_here(const char *sname)
{
    StcAlias *a = stc_find(sname, 0);

    return a && a->level == ncmp ? a->sym : NULL;
}

/* Retire every alias declared DEEPER than the level we are returning to.
   Called from sym_leave_scope, by which point ncmp is the enclosing level. */
static void stc_leave_scope(void)
{
    for (int i = 0; i < n_stc_alias; i++)
        if (stc_alias[i].level > ncmp)
            stc_alias[i].out_of_scope = 1;
}

/* Is there an in-scope entry called `sname` declared DEEPER than
   `level`? primary.c asks before accepting an automatic: it tries findloc
   first, which made an automatic in an OUTER block win over a static in an
   inner one — `int v; { static int v; use(v); }` read the automatic. C says
   the innermost declaration wins whatever its storage. */
int stc_shadows(const char *sname, int level)
{
    StcAlias *a = stc_find(sname, 0);

    return a && a->level > level;
}

/* 1 when a block in scope declares this name, other than as an automatic. */
int stc_named(const char *sname)
{
    return stc_find(sname, 0) != NULL;
}

SYMBOL *findstc(char* sname)
{
    char sname2[3 * NAMESIZE]; /* Should be enuff! */

    /* Innermost in-scope declaration wins. It counts as a use, as in findglb. */
    StcAlias *a = stc_find(sname, 0);
    if (a) {
        a->sym->refs++;
        return a->sym;
    }

    /* Fallback path: anything that reaches a local static without having gone
       through declare_local still resolves by the derived name. */
    snprintf(sname2,sizeof(sname2),"st_%s_%s",currfn ? currfn->name : "", sname);
    return (findglb(sname2));
}


/* A derived name (st_<fn>_<var>, 00goto_<fn>_<label>) can be longer than
   the symbol field. A name that already fits is stored as written.
   A longer one is stored under a 126-character key: a prefix of the
   full name, then 'x' and 16 hex digits of an FNV-1a-64 of the whole
   string. The same full string always gets the same key. A candidate
   that is already a symbol, or already the key of a different full
   string, is skipped and the hash is mixed with a counter. Two
   different strings therefore never share a stored name, and nothing
   is cut down to a bare prefix. A later direct identifier that spells
   a key already reserved for a different string is an error, not an
   alias. A direct identifier is still refused at 127 characters
   before it reaches here. */
typedef struct DerivedFull {
    char *full;
    char *key;
    UT_hash_handle hh;
} DerivedFull;

typedef struct DerivedSlot {
    char *key;
    UT_hash_handle hh;
} DerivedSlot;

static DerivedFull *derived_by_full;
static DerivedSlot *derived_by_key;

static uint64_t derived_fnv1a(const char *s)
{
    uint64_t h = 14695981039346656037ull;

    while (*s) {
        h ^= (unsigned char)*s++;
        h *= 1099511628211ull;
    }
    return h;
}

/* NAMESIZE-1 characters: keep, 'x', 16 hex digits. */
static void derived_key_text(char *key, const char *full, uint64_t h)
{
    size_t keep = (size_t)NAMESIZE - 1 - 17;
    size_t i;

    memcpy(key, full, keep);
    key[keep] = 'x';
    for (i = 16; i > 0; i--) {
        key[keep + i] = "0123456789abcdef"[h & 0xf];
        h >>= 4;
    }
    key[NAMESIZE - 1] = 0;
}

/* True when this spelling is already a symbol or a reserved key.
   Does not count as a use of the symbol. */
static int derived_key_taken(const char *key)
{
    SYMBOL *ptr;
    DerivedSlot *slot;

    HASH_FIND_STR(symtab, key, ptr);
    if (ptr)
        return 1;
    HASH_FIND_STR(derived_by_key, key, slot);
    return slot != NULL;
}

static const char *sym_storage_name(const char *sname)
{
    DerivedFull *hit;
    uint64_t h;
    unsigned try;

    if (sname == NULL || strlen(sname) < (size_t)NAMESIZE)
        return sname;

    HASH_FIND_STR(derived_by_full, sname, hit);
    if (hit)
        return hit->key;

    h = derived_fnv1a(sname);
    for (try = 0; try < 64; try++) {
        char candidate[NAMESIZE];
        char *fullcopy, *keycopy;
        DerivedFull *full;
        DerivedSlot *slot;
        uint64_t mix = h + (uint64_t)try * 0x9E3779B97F4A7C15ull;

        derived_key_text(candidate, sname, mix);
        if (derived_key_taken(candidate))
            continue;
        fullcopy = STRDUP(sname);
        keycopy = STRDUP(candidate);
        full = fullcopy && keycopy ? CALLOC(1, sizeof(*full)) : NULL;
        slot = full ? CALLOC(1, sizeof(*slot)) : NULL;
        if (!slot) {
            free(full);
            free(fullcopy);
            free(keycopy);
            errorfmt("Out of memory", 1);
            return sname;
        }
        full->full = fullcopy;
        full->key = keycopy;
        slot->key = keycopy;
        HASH_ADD_KEYPTR(hh, derived_by_full, full->full, strlen(full->full), full);
        HASH_ADD_KEYPTR(hh, derived_by_key, slot->key, strlen(slot->key), slot);
        return keycopy;
    }
    errorfmt("a symbol name is too long", 1);
    return sname;
}

/* A direct identifier that is already the key of some other full string. */
static int derived_name_blocked(const char *sname)
{
    DerivedFull *f;

    if (!sname || strlen(sname) >= (size_t)NAMESIZE)
        return 0;
    for (f = derived_by_full; f != NULL; f = f->hh.next)
        if (strcmp(f->key, sname) == 0 && strcmp(f->full, sname) != 0)
            return 1;
    return 0;
}

SYMBOL* findglb(const char* sname)
{
    SYMBOL *ptr;
    const char *key;

    if (derived_name_blocked(sname)) {
        errorfmt("a symbol name collides with a derived name", 1);
        return NULL;
    }
    key = sym_storage_name(sname);

    HASH_FIND_STR(symtab, key, ptr);
    /* Every lookup counts as a use. A function is dropped only if its count is
       back to zero after the calls that were inlined are subtracted, so an
       over-count merely keeps a function (ADR 0144). */
    if (ptr) ptr->refs++;

    return ptr;
}

SYMBOL* findloc(char* sname)
{
    SYMBOL* ptr;

    ptr = locptr - 1;
    while (ptr >= STARTLOC) {
        if (!ptr->out_of_scope && strcmp(sname, ptr->name) == 0)
            return ptr;
        --ptr;
    }
    return 0;
}

/* The symbol an identifier names here: the innermost declaration, whatever its
   storage. */
SYMBOL *find_visible(const char *sname)
{
    SYMBOL *ptr = findloc((char *)sname);

    if (ptr && !stc_shadows(sname, ptr->level))
        return ptr;
    ptr = findstc((char *)sname);
    return ptr ? ptr : findglb(sname);
}

/* Leave a block scope: mark every local declared since `from` out of scope so
   findloc no longer resolves it, but DON'T rewind locptr. The AST built for the
   block holds SYMBOL* into this storage and is lowered only after the whole
   function is parsed, so reusing the slots for a later sibling/nested block
   would alias two distinct locals onto one SYMBOL (the later decl's type would
   retroactively rewrite the earlier one). Keeping the storage live is correct;
   the IR's own liveness-based slot allocator still packs non-overlapping
   locals into shared frame slots, so this costs no frame space. */
void sym_leave_scope(SYMBOL *from)
{
    for (SYMBOL *p = from; p < locptr; p++)
        p->out_of_scope = 1;
    stc_leave_scope();       /* local statics scope with the block too */
}

// Probably not needed since we should clear up at the end of a compound
// statement...
void sym_undecl_frame(array *arr, SYMBOL *target, int need_undecl)
{
    return; // TODO: Something is broken/called at the wrong point in time
    SYMBOL *current = locptr;

    while (current != target) {
        SYMBOL *ptr = current - 1;

        if (need_undecl && ptr->name[0]) {
            array_add(arr, ast_undecl(ptr));
        }
        ptr->name[0] = 0;
        --current;
    }
}


/* `int a[]; int a[4];` in either order: both declarations give the size. The later
   type is the one an initialiser fills in, so the symbol takes that. */
static void array_composite(SYMBOL *ptr, Type *type)
{
    Type *old = ptr->ctype;

    if (type == NULL || old == NULL || old == type || type->kind != KIND_ARRAY || old->kind != KIND_ARRAY
        || !type_matches(type, old))
        return;
    if (type->len == -1) {
        type->len = old->len;
        type->size = old->size;
    } else if (old->len != -1)
        return;
    ptr->ctype = type;
}

SYMBOL* addglb(
    char* sname, Type *type, enum ident_type id, Kind kind,
    int value, enum storage_type storage)
{
    const char *key = sym_storage_name(sname);
    SYMBOL* ptr;
    if ((ptr = findglb(sname))) {
        /* an attribute on any declaration of a function holds for all of them */
        if (type && (type->flags & PUREATTR)) ptr->pure_attr = 1;
        /*
         * djm, this is not to be abused!!!!
         *
         * This bit of code allows us to overturn extern declaration of stuff,
         * Useful for those programs which extern everything in header files
         * 
         */
        array_composite(ptr, type);
        if ((ptr->storage == EXTERNAL && storage != EXTERNAL) ) {
            /* C2y (N3410): one identifier cannot have both external and internal linkage in a file. The
               extern declaration may be one inside a block, with no declaration in sight when it was made. */
            if ( storage == LSTATIC )
                warningfmt("linkage-conflict", "Static declaration of '%s' follows a declaration with external linkage", sname);
            ptr->storage = storage;
            ptr->ctype = type;
            return (ptr);
        }
        if ((ptr->storage == EXTERNAL && storage == EXTERNAL) ) {
            ptr->ctype = type;            
            return (ptr);
        }

        if ( type_matches(type, ptr->ctype) ) {
            return ptr;
        }

        multidef(sname);
        return (ptr);
    }
    ptr = CALLOC(1, sizeof(*ptr));
    initialise_sym(ptr, (char *)key, id, kind, storage);
    ptr->offset.i = value;
    ptr->ctype = type;
    if (type && (type->flags & PUREATTR)) ptr->pure_attr = 1;
    ptr->level = ncmp;
    ptr->scope_block = current_block;
    HASH_ADD_STR(symtab, name, ptr);  
    if ( id == ID_VARIABLE && !debug_size_pending(type) )
        debug_write_symbol(ptr); 
    ++glbcnt;
    return (ptr);
}

SYMBOL* addloc(
    char *sname,
    Type *type,
    enum ident_type id,
    Kind kind,
    int  offset)
{
    SYMBOL* cptr;

    if ((cptr = findloc(sname)) && cptr->level == ncmp ) {
        multidef(sname);
        return cptr;
    }
    if (locptr >= ENDLOC) {
        errorfmt("Local symbol table overflow", 1);
        return 0;
    }
    cptr = locptr++;
	memset(cptr, 0, sizeof(*cptr));
    initialise_sym(cptr, sname, id, kind, STKLOC);
    cptr->ctype = type;
    cptr->level = ncmp;
    cptr->scope_block = current_block;
    cptr->offset.i = offset;
    if ( param_scope_depth == 0 )       /* a prototype's parameter is only a scope entry */
        debug_write_symbol(cptr);
    return cptr;
}



/*
 * insert values into symbol table
 */

static void initialise_sym(
    SYMBOL* ptr,
    char* sname,
    enum ident_type id,
    Kind kind,
    enum storage_type storage)
{
    /* Callers pass the storage key from sym_storage_name. A derived
       name longer than this field has already been reduced there.
       Anything that still does not fit is refused whole: a prefix
       would make two different names one symbol. */
    {
        size_t room = sizeof(ptr->name);
        size_t n = strlen(sname);

        if (n >= room) {
            errorfmt("a symbol name is too long", 1);
            return;
        }
        memcpy(ptr->name, sname, n + 1);
    }
    ptr->ident = id;
    ptr->type = kind;
    ptr->storage = storage;
    ptr->flags = FLAGS_NONE;
    snprintf(ptr->declared_location, sizeof(ptr->declared_location),"%s:%d", Filename, lineno);
}
