/*
 * $Id: stddef.h,v 1.1 2013-04-19 15:42:47 stefano Exp $
 */

#ifndef __STDDEF_H__
#define __STDDEF_H__

#include <sys/types.h>

#ifndef _PTRDIFF_T
#define _PTRDIFF_T
typedef unsigned int ptrdiff_t;
#endif

#ifndef _WCHAR_T
#define _WCHAR_T
typedef int wchar_t;
#endif

#ifndef NULL
#define NULL ((void *)0)
#endif

#ifdef __SDCC
#define offsetof(t,m) __builtin_offsetof(t,m)
#endif

#ifdef __SCCZ80
#define offsetof(t,m) __builtin_offsetof(t,m)
#endif

/* C23: unreachable() says this point cannot be reached, and nullptr_t is the type of nullptr (a null void pointer
   for 80cc). sdcc has the keyword and the builtin only with -std=c23; sccz80 has neither. */
#if defined(__80CC) || (defined(__SDCC) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L)
#define unreachable() __builtin_unreachable()
typedef typeof(nullptr) nullptr_t;
#endif

#endif

