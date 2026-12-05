//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include <stdlib.h>
#include <string.h>

// assertions
#define xassert(f)      ((void)((!!(f)) || xassert_(#f, __FILE__, __LINE__)))

void save_progname(const char* progname);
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

// intern a string in the string pool and return a pointer to it
const char* spool_add(const char* str);
