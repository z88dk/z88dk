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

/* NULL stays ((void *)0) for sccz80, 80cc and zsdcc. A nullptr expansion
   would be a keyword on one compiler and an identifier on another. */
#ifndef NULL
#define NULL ((void *)0)
#endif

#ifdef __SDCC
#define offsetof(t,m) __builtin_offsetof(t,m)
#endif

#ifdef __SCCZ80
#define offsetof(t,m) __builtin_offsetof(t,m)
#endif

/* C23 nullptr_t is the type of nullptr. 80cc and sdcc (-std=c23) spell it
   with typeof: under 80cc that is void *. sccz80 has nullptr and no typeof,
   so the same type is written void *. sccz80 has no unreachable(). */
/* 80cc also defines __SCCZ80, and it already typedefs nullptr_t below. */
#if defined(__SCCZ80) && !defined(__80CC)
typedef void *nullptr_t;
#endif

#if defined(__80CC) || (defined(__SDCC) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L)
#define unreachable() __builtin_unreachable()
typedef typeof(nullptr) nullptr_t;
#endif

#endif

