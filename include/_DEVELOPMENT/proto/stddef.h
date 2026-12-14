include(__link__.m4)

#ifndef __STDDEF_H__
#define __STDDEF_H__

#include <sys/compiler.h>

/* NULL stays ((void *)0) for sccz80, 80cc and zsdcc. A nullptr expansion
   would be a keyword on one compiler and an identifier on another. */
#ifndef NULL
#define NULL          ((void *)0)
#endif

typedef int           ptrdiff_t;

#ifndef _SIZE_T
#define _SIZE_T
typedef unsigned int  size_t;
#endif

typedef unsigned char max_align_t;

#ifndef _WCHAR_T
#define _WCHAR_T
typedef unsigned char wchar_t;
#endif

#ifdef __SDCC

#define offsetof(t,m) __builtin_offsetof(t,m)

#endif

#ifdef __SCCZ80

#define offsetof(t,m) __builtin_offsetof(t,m)

#endif

/* 80cc also defines __SCCZ80. It typedefs nullptr_t from typeof below.
   sccz80 spells the same type typeof(nullptr). */
#if defined(__SCCZ80) && !defined(__80CC)
typedef typeof(nullptr) nullptr_t;
#endif

#if defined(__80CC) || (defined(__SDCC) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L)
#define unreachable() __builtin_unreachable()
typedef typeof(nullptr) nullptr_t;
#endif

#endif
