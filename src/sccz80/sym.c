/*
 *      Small C+ Compiler
 *
 *      Routines for symbol hashing etc
 *
 *      $Id: sym.c,v 1.3 2004-03-26 22:06:09 denniz Exp $
 */

#include "ccdefs.h"

static void initialise_sym(SYMBOL *ptr, char *sname, enum ident_type id, Kind kind, enum storage_type storage);
static void copy_const(SYMBOL *ptr);
static int array_incomplete(Type *type);
static int keep_complete_array(Type *old, Type *type);
static void adopt_incomplete_array(SYMBOL *ptr, Type *type);



/* djm
 * Find a local static variable - uses findglb after first kludging the
 * name to a hopefully unique identifier!
 */

SYMBOL *findstc(char* sname)
{
    char sname2[3 * NAMESIZE]; /* Should be enuff! */

    /* currfn stays set only while its body is compiled. A file-scope
       lookup must not see that function's local statics. */
    if (currfn == NULL)
        return NULL;
    snprintf(sname2,sizeof(sname2),"st_%s_%s", currfn->name, sname);
    return (findglb(sname2));
}


SYMBOL* findglb(const char* sname)
{
    SYMBOL *ptr;

    HASH_FIND_STR(symtab, sname, ptr);

    return ptr;
}

SYMBOL* findloc(char* sname)
{
    SYMBOL* ptr;

    ptr = locptr - 1;
    while (ptr >= STARTLOC) {
        if (strcmp(sname, ptr->name) == 0)
            return ptr;
        --ptr;
    }
    return 0;
}



/* An array whose length is not known yet. */
static int array_incomplete(Type *type)
{
    return type && type->kind == KIND_ARRAY && type->size < 0;
}

/* A complete array keeps its length. A later [] must not shrink it. */
static int keep_complete_array(Type *old, Type *type)
{
    return old && old->kind == KIND_ARRAY && old->size >= 0 && array_incomplete(type);
}

/* The new type is the one initials() will size. Point the symbol at it
   while the old type is still incomplete. */
static void adopt_incomplete_array(SYMBOL *ptr, Type *type)
{
    if (array_incomplete(ptr->ctype) && type && type->kind == KIND_ARRAY) {
        ptr->ctype = type;
        copy_const(ptr);
    }
}

SYMBOL* addglb(
    char* sname, Type *type, enum ident_type id, Kind kind,
    int value, enum storage_type storage)
{
    SYMBOL* ptr;
    if ((ptr = findglb(sname))) {
        /*
         * djm, this is not to be abused!!!!
         *
         * This bit of code allows us to overturn extern declaration of stuff,
         * Useful for those programs which extern everything in header files
         * 
         */
        if ((ptr->storage == EXTERNAL && storage != EXTERNAL) ) {
            ptr->storage = storage;
            if (!keep_complete_array(ptr->ctype, type))
                ptr->ctype = type;
            copy_const(ptr);
            return (ptr);
        }
        if ((ptr->storage == EXTERNAL && storage == EXTERNAL) ) {
            if (!keep_complete_array(ptr->ctype, type))
                ptr->ctype = type;
            copy_const(ptr);
            return (ptr);
        }

        if ( type_matches(type, ptr->ctype) ) {
            adopt_incomplete_array(ptr, type);
            return ptr;
        }

        multidef(sname);
        return (ptr);
    }
    ptr = CALLOC(1, sizeof(*ptr));
    initialise_sym(ptr, sname, id, kind, storage);
    ptr->offset.i = value;
    ptr->ctype = type;
    copy_const(ptr);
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
    copy_const(cptr);
    cptr->level = ncmp;
    cptr->scope_block = current_block;
    cptr->offset.i = offset;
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
    if (!copy_fit(ptr->name, sizeof(ptr->name), sname)) {
        fprintf(stderr, "Symbol name is too long\n");
        ccabort();
    }
    ptr->ident = id;
    ptr->type = kind;
    ptr->storage = storage;
    ptr->flags = FLAGS_NONE;
    snprintf(ptr->declared_location, sizeof(ptr->declared_location),"%s:%d", Filename, lineno);
}

/* SYMBOL.isconst is what store() checks. The qualifier lives on the type. */
static void copy_const(SYMBOL *ptr)
{
    ptr->isconst = (ptr->ctype && ptr->ctype->isconst) ? 1 : 0;
}
