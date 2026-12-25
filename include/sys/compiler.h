

#ifndef __SYS_COMPILER_H__
#define __SYS_COMPILER_H__

#include <sys/proto.h>

#if defined(__CLION_IDE__) | defined(__INTELLISENSE__)

#define __LIB__
#define __SMALLC
#define __SAVEFRAME__
#define __z88dk_fastcall
#define __FASTCALL__
#define __CALLEE__
#define __SCCZ80
#define __Z80
#define __naked
#define __z88dk_callee
#define __stdc
#define __smallc
#define __smallconly
#define __preserves_regs(x...)
#define __no_z88dk_declspec
#define __at(x)
#define __sfr
#define __vasmallc

#else

/* Temporary fix to turn off features not supported by sdcc */
#if __SDCC | __clang__ | __XCC | __X80CC
#define __LIB__
#define __SAVEFRAME__
#define __SMALLC
#define far
#define __vasmallc
#define __Z88DK_R2L_CALLING_CONVENTION 1
#define __stdc
#define __z88dk_deprecated
#define __z88dk_sdccdecl

#if __SDCC
// __smallconly is for functions that only come in a smallc variant
#define __smallconly __smallc
#else
// Clang - we're out of luck
#define __smallconly
#endif

// Make intellisense run easier..
#if __clang__ | __CLANG | __XCC | __X80CC
#define __STDC_ABI_ONLY
#if defined(__LLVMZ80)
#define __smallc __attribute__((smallc))
#define __z88dk_callee __attribute__((z88dk_callee))
#define __z88dk_fastcall __attribute__((z88dk_fastcall))
#else
#define __smallc
#define __z88dk_callee
#define __z88dk_fastcall
#endif
#endif

#else
// sccz80 case
#define __SMALLC __smallc
#define __smallconly __smallc
#define __vasmallc __smallc
#define __z88dk_deprecated
#endif

#endif

/* A function with no effect but its result, and that returns. 80cc folds, hoists out of
   loops and drops calls to it; the other compilers do not use the hint. __z88dk_pure may
   read memory it is given or global memory, __z88dk_const reads none. Put it after the
   declarator: `extern size_t __LIB__ strlen_fastcall(const char *s) __z88dk_fastcall __z88dk_pure;`
   Only a function with scalar arguments and result is used this way. */
#if defined(__80CC) && !defined(__CLION_IDE__) && !defined(__INTELLISENSE__)
#define __z88dk_pure __attribute__((pure))
#define __z88dk_const __attribute__((const))
#else
#define __z88dk_pure
#define __z88dk_const
#endif

/* 80cc inlines the memory builtins on these CPUs too. */
#if (defined(__8080) || defined(__8085)) && !defined(__80CC)
#define __DISABLE_BUILTIN
#endif

#if __SDCC && __GBZ80
#define __DISABLE_BUILTIN
#define __z88dk_fastcall
#endif

#define NONBANKED __nonbanked
#define BANKED __banked

#define __CHAR_LF '\n'
#define __CHAR_CR '\r'


#endif
