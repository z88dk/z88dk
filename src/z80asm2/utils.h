//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

void save_progname(const char* progname);
const char* get_progname(void);

// assertions
#define xassert(f)      do { if (!(f)) xassert_(#f, __FILE__, __LINE__); } while (0)

void xassert_(const char* expr, const char* file, int line_num);


// memory allocation that dies on failure
void* xmalloc_check_(void* p, const char* file, int line_num);
char* xmalloc_strndup_(const char* str, size_t n);

#define XMALLOC_CHECK(type, p)	((type)(xmalloc_check_((p), __FILE__, __LINE__)))

#define xmalloc(size)		XMALLOC_CHECK(void*, malloc(size))
#define xcalloc(count,size)	XMALLOC_CHECK(void*, calloc((count), (size)))
#define xrealloc(p,size)	XMALLOC_CHECK(void*, realloc((p), (size)))
#define xfree(p)			do { free(p); (p) = NULL; } while (0)
#define xstrdup(s)			XMALLOC_CHECK(char*, strdup(s))
#define xstrndup(s, n)		XMALLOC_CHECK(char*, xmalloc_strndup_((s), (n)))

#define xnew(type)			XMALLOC_CHECK(type*, calloc(1, sizeof(type)))


// grow a vector
#define VECTOR_INIT_SIZE    16

#define VECTOR_GROW(ptr, size, capacity, type) \
    do { \
        if ((size) >= (capacity)) { \
            (capacity) = (capacity) ? (capacity) * 2 : VECTOR_INIT_SIZE; \
            (ptr) = xrealloc((ptr), \
                (capacity) * sizeof(type)); \
        } \
    } while (0)


// intern a string in the string pool and return a pointer to it
const char* spool_add(const char* str);
const char* spool_add_n(const char* str, size_t size);
const char* spool_printf(const char* fmt, ...);


// ctype signed vs unsigned
static inline bool ascii_isdigit(int c) {
    return c >= '0' && c <= '9';
}

static inline bool ascii_isxdigit(int c) {
    return ascii_isdigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static inline bool ascii_isalpha(int c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static inline bool ascii_isalnum(int c) {
    return ascii_isalpha(c) || ascii_isdigit(c);
}

static inline bool ascii_isspace(int c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'
           || c == '\v';
}

static inline int ascii_tolower(int c) {
    return (c >= 'A' && c <= 'Z') ? (c - 'A' + 'a') : c;
}

static inline int ascii_toupper(int c) {
    return (c >= 'a' && c <= 'z') ? (c - 'a' + 'A') : c;
}

static inline int ascii_digit_value(int c) {
    return c >= '0' && c <= '9' ? c - '0' :
           c >= 'a' && c <= 'f' ? c - 'a' + 10 :
           c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}


// format a number in decimal with optional minus sign, and return the
// string in the string pool
// NOTE: need to output decimal so that REPTC is predictable
const char* format_number(int value);

// format a string with escapes for non-printable chars and with double quotes
// result in the string pool
const char* format_c_string(const char* value);


// file pathname manipulations; return strings in string pool
// for "dir/file.asm":
const char* file_filename(const char* filename);// "file.asm"
const char* file_ext(const char* filename);     // ".asm"
const char* file_basename(const char* filename);// "file"
const char* file_dirname(const char* filename); // "dir" or "."
const char* file_replace_ext(const char* filename, const char* new_ext);

// filesystem checks
bool file_is_regular(const char* filename);
