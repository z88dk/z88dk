//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "uthash.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//-----------------------------------------------------------------------------
// assertions
//-----------------------------------------------------------------------------
static const char* g_progname = "";

void save_progname(const char* progname) {
    g_progname = progname;
}

const char* get_progname(void) {
    return g_progname;
}

void xassert_(const char* expr, const char* file, int line_num) {
    if (g_progname && strlen(g_progname)) {
        fprintf(stderr, "%s: ", g_progname);
    }
    fprintf(stderr, "Assertion failed: %s, file %s, line %d\n",
            expr, file, line_num);
    exit(EXIT_FAILURE);
}

//-----------------------------------------------------------------------------
// memory allocation that dies on failure
//-----------------------------------------------------------------------------
void* xmalloc_check_(void* p, const char* file, int line_num) {
    if (!p) {
        if (g_progname && strlen(g_progname)) {
            fprintf(stderr, "%s: ", g_progname);
        }
        fprintf(stderr, "Memory allocation error: file %s, line %d\n",
                file, line_num);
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

const char* spool_add_n(const char* str, size_t size) {
    char* temp = xstrndup(str, size);
    const char* result = spool_add(temp);
    xfree(temp);
    return result;
}

static const char* file_last_separator(const char* filename) {
    for (size_t i = strlen(filename); i-- > 0; ) {
        if (filename[i] == '/' || filename[i] == '\\') {
            return filename + i;
        }
    }
    return NULL;
}

static const char* file_last_dot(const char* filename) {
    for (size_t i = strlen(filename); i-- > 0; ) {
        if (filename[i] == '.') {
            return filename + i;
        }
    }
    return NULL;
}

const char* format_number(int value) {
    char buffer[32];
    if (abs(value) < 10) {
        snprintf(buffer, sizeof(buffer), "%d", value);
    }
    else if (value < 0) {
        snprintf(buffer, sizeof(buffer), "-$%04x", -value);
    }
    else {
        snprintf(buffer, sizeof(buffer), "$%04x", value);
    }
    return spool_add(buffer);
}

const char* file_stem(const char* filename) {
    const char* last_sep = file_last_separator(filename);
    if (last_sep == NULL) {
        return spool_add(filename);
    }
    else {
        return spool_add(last_sep + 1);
    }
}

const char* file_ext(const char* filename) {
    const char* stem = file_stem(filename);
    const char* dot = file_last_dot(stem);
    if (dot == NULL) {
        return spool_add("");
    }
    else {
        return spool_add(dot);
    }
}

const char* file_basename(const char* filename) {
    const char* stem = file_stem(filename);
    const char* dot = file_last_dot(stem);
    if (dot == NULL) {
        return spool_add(stem);
    }
    else {
        return spool_add_n(stem, dot - stem);
    }
}
