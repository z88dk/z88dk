//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "uthash.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>

//-----------------------------------------------------------------------------
// memory allocation that dies on failure
//-----------------------------------------------------------------------------
static const char* g_progname = "";

void xmalloc_init(const char* progname) {
    g_progname = progname;
}

void* xmalloc_check_(void* p, const char* file, int line_num) {
    if (!p) {
        if (g_progname && strlen(g_progname)) {
            fprintf(stderr, "%s: ", g_progname);
        }
        fprintf(stderr, "memory allocation error at %s:%d\n", file, line_num);
        exit(EXIT_FAILURE);
    }
    return p;
}

char* xmalloc_strndup_(const char* str, size_t n) {
    char* p = malloc(n + 1);
    if (!p) {
        return NULL;
    }
    else {
        strncpy(p, str, n);
        p[n] = '\0';
        return p;
    }
}

//-----------------------------------------------------------------------------
// string pool
//-----------------------------------------------------------------------------
typedef struct {
    char* str;
    UT_hash_handle hh;
} StringPool;

static StringPool* string_pool = NULL;

const char* spool_add(const char* str) {
    StringPool* s;
    HASH_FIND_STR(string_pool, str, s);
    if (s) {
        return s->str;
    }

    s = xnew(StringPool);
    s->str = xstrdup(str);
    HASH_ADD_STR(string_pool, str, s);
    return s->str;
}
