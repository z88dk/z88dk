//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#include "uthash.h"
#include "utils.h"
#include "utstring.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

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

const char* spool_printf(const char* fmt, ...) {
    UT_string* str;
    utstring_new(str);
    va_list ap;
    va_start(ap, fmt);
    utstring_printf_va(str, fmt, ap);
    va_end(ap);
    const char* result = spool_add(utstring_body(str));
    utstring_free(str);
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

// NOTE: need to output decimal so that REPTC is predictable
const char* format_number(int value) {
    return spool_printf("%d", value);
}

const char* format_c_string(const char* value) {
    UT_string* str;
    utstring_new(str);

    utstring_printf(str, "\"");
    for (const char* p = value; *p; p++) {
        unsigned char c = (unsigned char) * p;
        switch (c) {
        case '\n':
            utstring_printf(str, "\\n");
            break;
        case '\t':
            utstring_printf(str, "\\t");
            break;
        case '\r':
            utstring_printf(str, "\\r");
            break;
        case '\b':
            utstring_printf(str, "\\b");
            break;
        case '\a':
            utstring_printf(str, "\\a");
            break;
        case '\f':
            utstring_printf(str, "\\f");
            break;
        case '\v':
            utstring_printf(str, "\\v");
            break;
        case '\\':
            utstring_printf(str, "\\\\");
            break;
        case '\'':
            utstring_printf(str, "\\'");
            break;
        case '"':
            utstring_printf(str, "\\\"");
            break;
        case '?':
            utstring_printf(str, "\\?");
            break;
        default:
            if (c >= 0x20 && c <= 0x7E) {
                utstring_bincpy(str, &c, 1);
            }
            else if (c < 8) {
                utstring_printf(str, "\\%d", c);
            }
            else {
                utstring_printf(str, "\\x%02x", c);
            }
        }
    }
    utstring_printf(str, "\"");

    const char* result = spool_add(utstring_body(str));
    utstring_free(str);
    return result;
}

const char* file_filename(const char* filename) {
    const char* last_sep = file_last_separator(filename);
    if (last_sep == NULL) {
        return spool_add(filename);
    }
    else {
        return spool_add(last_sep + 1);
    }
}

const char* file_ext(const char* filename) {
    const char* filename_part = file_filename(filename);
    const char* dot = file_last_dot(filename_part);
    if (dot == NULL) {
        return spool_add("");
    }
    else {
        return spool_add(dot);
    }
}

const char* file_basename(const char* filename) {
    const char* filename_part = file_filename(filename);
    const char* dot = file_last_dot(filename_part);
    if (dot == NULL) {
        return spool_add(filename_part);
    }
    else {
        return spool_add_n(filename_part, dot - filename_part);
    }
}

const char* file_dirname(const char* filename) {
    const char* last_sep = file_last_separator(filename);
    if (last_sep == NULL) {
        return spool_add(".");
    }
    else {
        return spool_add_n(filename, last_sep - filename);
    }
}

const char* file_replace_ext(const char* filename, const char* new_ext) {
    const char* basename = file_basename(filename);
    const char* dir = file_dirname(filename);
    return spool_printf("%s/%s%s", dir, basename, new_ext);
}

bool file_is_regular(const char* filename) {
    struct stat st;
    return stat(filename, &st) == 0 &&
           (st.st_mode & S_IFMT) == S_IFREG;
}
