#ifndef __STDLIB_H__
#define __STDLIB_H__

/*
 * Lots of nice support functions here and a few defines
 * to support some functions
 *
 * $Id: stdlib.h,v 1.51 2016-07-10 20:59:19 dom Exp $
 */

#include <sys/compiler.h>
#include <sys/types.h>
#include <stdint.h>

/* Functions that never return; only 80cc uses it to drop dead code after a call */
#ifndef __Z88DK_NORETURN
#ifdef __80CC
#define __Z88DK_NORETURN _Noreturn
#else
#define __Z88DK_NORETURN
#endif
#endif


/**********************************/
/* STANDARD K&R LIBRARY FUNCTIONS */
/**********************************/


//////////////////////////////////
//// String <-> Number Conversions
//////////////////////////////////

// double atof(char *s);
// atof: classic sccz80 archives with a public implementation.
// math32/mbf32/daimath32/am9511/cpc/genmath use cimpl atof, which skips
// leading whitespace and accepts a sign. mc68882 uses asm_strtod.
// math48's sccz80 _atof is the sdcc wrapper.
// fastmath/math16/mbf64/math48/bbc have no working sccz80 _atof.
#if defined(__MATH_MATH32) || defined(__MATH_MC68882) \
    || defined(__MATH_MBF32) || defined(__MATH_DAI32) \
    || defined(__MATH_AM9511) || defined(__MATH_CPC) \
    || defined(__MATH_GENMATH)
__ZPROTO1(double,,,atof,const char *,s,)
#endif

__ZPROTO1(int,__LIB__,,atoi,const char *,s,__z88dk_pure)
#ifndef __STDC_ABI_ONLY
extern int  __LIB__   atoi_fastcall(const char *s) __z88dk_fastcall __z88dk_pure;
#define atoi(x) atoi_fastcall(x)
#endif

__ZPROTO1(long,__LIB__,,atol,const char *,s,__z88dk_pure)
#ifndef __STDC_ABI_ONLY
extern long __LIB__   atol_fastcall(const char *s) __z88dk_fastcall __z88dk_pure;
#define atol(x) atol_fastcall(x)
#endif

__ZPROTO3(char,*,itoa,int,num,char *,buf,int,radix)
#ifndef __STDC_ABI_ONLY
extern char __LIB__ *itoa_callee(int num,char *buf,int radix) __smallc __z88dk_callee;
#define itoa(a,b,c) itoa_callee(a,b,c)
#endif

__ZPROTO3(char,*,ltoa,long,num,char *,buf,int,radix)
#ifndef __STDC_ABI_ONLY
extern char __LIB__ *ltoa_callee(long num,char *buf,int radix) __smallc __z88dk_callee;
#define ltoa(a,b,c) ltoa_callee(a,b,c)
#endif

__ZPROTO3(long,,strtol,char *,nptr,char **,endptr,int,base)
#ifndef __STDC_ABI_ONLY
extern long __LIB__ strtol_callee(char *nptr,char **endptr,int base) __smallc __z88dk_callee;
#define strtol(a,b,c) strtol_callee(a,b,c)
#endif

__ZPROTO3(uint32_t,,strtoul,char *,nptr,char **,endptr,int,base)
#ifndef __STDC_ABI_ONLY
extern uint32_t __LIB__ strtoul_callee(char *nptr,char **endptr,int base) __smallc __z88dk_callee;
#define strtoul(a,b,c) strtoul_callee(a,b,c)
#endif

__ZPROTO3(char,*,ultoa,uint32_t,num,char *,buf,int,radix)
#ifndef __STDC_ABI_ONLY
extern char __LIB__ *ultoa_callee(uint32_t num,char *buf,int radix) __smallc __z88dk_callee;
#define ultoa(a,b,c) ultoa_callee(a,b,c)
#endif

__ZPROTO3(char,*,utoa,uint16_t,num,char *,buf,int,radix)
#ifndef __STDC_ABI_ONLY
extern char __LIB__ *utoa_callee(uint16_t num,char *buf,int radix) __smallc __z88dk_callee;
#define utoa(a,b,c) utoa_callee(a,b,c)
#endif


// strtod is declared for the classic libraries whose link provides it.
// Z80-family clib asm_strtod (stdlib/c/sccz80/strtod.asm): math32, math48,
// mc68882. Hex and inf/nan follow __CLIB_OPT_STRTOD, which the shipped
// config leaves at 0, so those forms stay unrecognized.
// cimpl strtod (hex; inf and nan unrecognized), from the maths archive:
// am9511 on every product, math32 on 8080/8085/gbz80/vm1, and mbf32 and
// daimath32 on every product those libraries build, including Z80.
// genmath and CPC supply atof only. The clib strtod does not link there.
#if defined(__MATH_MATH32) || defined(__MATH_MATH48) || defined(__MATH_AM9511) \
    || defined(__MATH_MC68882) || defined(__MATH_MBF32) || defined(__MATH_DAI32)
extern double strtod(const char *nptr, char **endptr);
#endif

/* 64 bit is only available with sdcc */
__ZPROTO1(long long,,,atoll,char *,buf,__smallc)
#ifndef __STDC_ABI_ONLY
extern long long atoll_callee(char *buf) __z88dk_callee __smallc;
#define atoll(a) atoll_callee(a)
#endif


extern char *lltoa(long long num,char *buf,int radix) __smallc;
#ifndef __STDC_ABI_ONLY
extern char *lltoa_callee(long long num,char *buf,int radix) __z88dk_callee __smallc;
#define lltoa(a,b,c) lltoa_callee(a,b,c)
#endif


extern long long strtoll(char *nptr,char **endptr,int base) __smallc;
#ifndef __STDC_ABI_ONLY
extern long long strtoll_callee(char *nptr,char **endptr,int base) __z88dk_callee __smallc;
#define strtoll(a,b,c) strtoll_callee(a,b,c)
#endif


extern unsigned long long strtoull(char *nptr,char **endptr,int base) __smallc;
#ifndef __STDC_ABI_ONLY
extern unsigned long long strtoull_callee(char *nptr,char **endptr,int base) __z88dk_callee __smallc;
#define strtoull(a,b,c) strtoull_callee(a,b,c)
#endif


extern char *ulltoa(unsigned long long num,char *buf,int radix) __smallc;
#ifndef __STDC_ABI_ONLY
extern char *ulltoa_callee(unsigned long long num,char *buf,int radix) __z88dk_callee __smallc;
#define ulltoa(a,b,c) ulltoa_callee(a,b,c)
#endif

///////////////////
//// Random Numbers
///////////////////

#define RAND_MAX    32767

extern int  __LIB__              rand(void);
__ZPROTO1(void,__LIB__,,srand,unsigned int,seed,)
#ifndef __STDC_ABI_ONLY
extern void __LIB__  srand_fastcall(unsigned int seed) __z88dk_fastcall;
#define srand(x) srand_fastcall(x)
#endif

// Not sure why Rex has it's own rand() routine using different seed?

#define randRex() rand()

//////////////////////
//// Memory Allocation
//////////////////////

// Before using the malloc library you must initialize the heap -- see malloc.h for details
// calloc(), malloc(), realloc(), free(), mallinit(), mallinfo(), sbrk()
// ot use the -DAMALLOC option to let z88dk doing it automatically

#include <malloc.h>

///////////////////////
//// System Environment
///////////////////////

// Z88: abort is a macro to exit with RC_Err - only for apps

#define abort() exit(15)

#define EXIT_FAILURE   1
#define EXIT_SUCCESS   0

__ZPROTO1(__Z88DK_NORETURN void,__LIB__,,exit,int,status,)
extern int  __LIB__  atexit(void (*func)(void));

#ifndef __STDC_ABI_ONLY
extern __Z88DK_NORETURN void __LIB__  exit_fastcall(int status) __z88dk_fastcall;
extern int  __LIB__  atexit_fastcall(void (*func)(void)) __z88dk_fastcall;
#define exit(x) exit_fastcall(x)
#define atexit(x) atexit_fastcall(x)
#endif

// int system(char *s);                     /* might be implemented in target's library but doubtful */

// Environment variables, may be present in fcntl library
__ZPROTO1(char,__LIB__,*,getenv,const char *,name,)
__ZPROTO3(char,*,getenv_r,const char *,name,char *,buf,size_t,len)
__ZPROTO3(int,,setenv,const char *,name,const char *,value,int,overflow)
__ZPROTO1(int,__LIB__,,unsetenv,const char *,name,)



__ZPROTO3(int,,getopt,int,argc,char **,argv,const char *,optstring)


extern   char *optarg;                      /* getopt(3) external variables */
extern   int opterr;
extern   int optind;
extern   int optopt;
extern   int optreset;

//////////////////
//// Search & Sort
//////////////////

// These are not quite ansi (array items are assumed to be two bytes in length).  Also look
// into the heapsort implementation in the abstract data types library (adt.h) as a stack-
// usage-free alternative to quicksort.
//
// void *cmp == char (*cmp)(void *key, void *datum);

// One shared search/sort core.  sccz80 links the bare names (__LIB__), sdcc the
// _-prefixed ones; each entry embeds its own comparator thunk, so a single
// classic library serves both compilers (see classic/stdlib/{qsort,bsearch}.asm).
extern void __LIB__   qsort(void *base, unsigned int nmemb, unsigned int size, int (*compar)(const void *, const void *)) __smallc;
extern void __LIB__  *bsearch(void *key, void *base, unsigned int nmemb, unsigned int size, int (*compar)(const void *, const void *)) __smallc;

// l_qsort()/l_bsearch() operate on arrays of 2-byte items (pointers/ints),
// sharing the one core rather than a separate little implementation.
#define l_qsort(a,b,c)     qsort(a,b,2,c)
#define l_bsearch(a,b,c,d) bsearch(a,b,c,2,d)


//////////////////////////
//// Division routines
//////////////////////////

typedef struct
{

   int rem;
   int quot;

} div_t;

typedef struct
{

   unsigned int rem;
   unsigned int quot;

} divu_t;

typedef struct
{

   long quot;
   long rem;

} ldiv_t;

typedef struct
{

   unsigned long quot;
   unsigned long rem;

} ldivu_t;

__ZPROTO3(void,,_div_,div_t *,d,int,numer,int,denom)
#ifndef __STDC_ABI_ONLY
extern void __LIB__ _div__callee(div_t *d,int numer,int denom) __smallc __z88dk_callee;
#define _div_(a,b,c) _div__callee(a,b,c)
#endif


__ZPROTO3(void,,_divu_,divu_t *,d,unsigned int,numer,unsigned int,denom)
#ifndef __STDC_ABI_ONLY
extern void __LIB__ _divu__callee(divu_t *d,unsigned int numer,unsigned int denom) __smallc __z88dk_callee;
#define _divu_(a,b,c) _divu__callee(a,b,c)
#endif


__ZPROTO3(void,,_ldiv_,ldiv_t *,ld,long,numer,long,denom)
#ifndef __STDC_ABI_ONLY
extern void __LIB__ _ldiv__callee(ldiv_t *ld,long numer,long denom) __smallc __z88dk_callee;
#define _ldiv_(a,b,c) _ldiv__callee(a,b,c)
#endif


__ZPROTO3(void,,_ldivu_,ldivu_t *,ld,unsigned long,numer,unsigned long,denom)
#ifndef __STDC_ABI_ONLY
extern void __LIB__ _ldivu__callee(ldivu_t *ld,unsigned long numer,unsigned long denom) __smallc __z88dk_callee;
#define _ldivu_(a,b,c) _ldivu__callee(a,b,c)
#endif



//////////////////////////
//// Misc Number Functions
//////////////////////////

__ZPROTO1(int,__LIB__,,abs,int,n,__z88dk_pure)
#ifndef __STDC_ABI_ONLY
extern int  __LIB__  abs_fastcall(int n) __z88dk_fastcall __z88dk_pure;
#define abs(x) abs_fastcall(x)
#endif

__ZPROTO1(long,__LIB__,,labs,long,n,__z88dk_pure)
#ifndef __STDC_ABI_ONLY
extern long  __LIB__  labs_fastcall(long n) __z88dk_fastcall __z88dk_pure;
#define labs(x) labs_fastcall(x)
#endif


__ZPROTO1(uint,__LIB__,,isqrt,uint,n,)
#ifndef __STDC_ABI_ONLY
extern uint __LIB__  isqrt_fastcall(uint n) __z88dk_fastcall;
#define isqrt(x) isqrt_fastcall(x)
#endif


/******************************************************/
/* NON-STANDARD BUT GENERALLY USEFUL FOR Z80 MACHINES */
/******************************************************/


//////////////
//// I/O PORTS
//////////////

// For accessing 16-bit i/o ports from C.  The macros can be
// used to inline code if the parameters resolve to constants.

__ZPROTO1(unsigned int,__LIB__,,inp,unsigned int,port,)
#ifndef __STDC_ABI_ONLY
extern unsigned int  __LIB__  inp_fastcall(unsigned int port) __z88dk_fastcall;
#define inp(p) inp_fastcall(p)
#endif

__ZPROTO2(void,,outp,unsigned int,port,unsigned int,byte)
#ifndef __STDC_ABI_ONLY
extern void  __LIB__  outp_callee(unsigned int port, unsigned int byte) __smallc __z88dk_callee;
#define outp(a,b) outp_callee(a,b)
#endif

#define M_INP(port) asm("ld\tbc,"#port"\nin\tl,(c)\nld\th,0\n");
#define M_INP8(port) asm("in\ta,("#port")\nld\tl,a\nld\th,0\n");
#define M_OUTP(port,byte) asm("ld\tbc,"#port"\nld\ta,"#byte"\nout\t(c),a\n");
#define M_OUTP8(port,byte) asm("ld\ta,"#byte"\nout\t("#port"),a\n");

///////////////////////////////
//// Direct Memory Manipulation
///////////////////////////////

extern void __LIB__  *swapendian(void *addr) __z88dk_fastcall;


// These (and more) are also available in <arch/z80.h>
#define bpoke(a,b)  (*(unsigned char *)(a) = b)
#define wpoke(a,b)  (*(unsigned int *)(a) = b)

#define bpeek(a)    (*(unsigned char *)(a))
#define wpeek(a)    (*(unsigned int *)(a))

// Legacy macros
#define M_BPOKE(addr,byte) (*(unsigned char *)(a) = b)
#define M_WPOKE(addr,word) (*(unsigned int *)(a) = b)
#define M_BPEEK(addr)      (*(unsigned char *)(a))
#define M_WPEEK(addr)      (*(unsigned int *)(a))

//////////////////////////////////////////////////
// Timing (some are non-standard)
//////////////////////////////////////////////////

// ACCURATE T-STATE DELAY
extern void   __LIB__    t_delay(unsigned int tstates) __z88dk_fastcall;   // at least 141 T

extern int __LIB__ __SAVEFRAME__     sleep (int secs);
#ifndef __STDC_ABI_ONLY
extern int __LIB__ __SAVEFRAME__     sleep_fastcall (int secs) __z88dk_fastcall;
#define sleep(x) sleep_fastcall(x)
#endif

__ZPROTO1(void,__LIB__,,msleep,unsigned int,milliseconds,)
#ifndef __STDC_ABI_ONLY
extern int __LIB__  msleep_fastcall (unsigned int milliseconds) __z88dk_fastcall;
#define msleep(x) msleep_fastcall(x)
#endif

#ifdef __Z88__
/* Sleep for a number of centiseconds */
extern void __LIB__    __SAVEFRAME__  csleep(unsigned int centiseconds) __z88dk_fastcall;
#else
#define csleep(x) msleep((x) * 10)
#endif


/*********/
/* OTHER */
/*********/

// Non standard stdlib.h defs (mode is ignored)
// Extract a given number of bits from a byte string (at specified bit position) and load into a long value
__ZPROTO3(unsigned long,,extract_bits,unsigned char *,data,unsigned int,start,unsigned int,size)
#ifndef __STDC_ABI_ONLY
extern unsigned long __LIB__   extract_bits_callee(unsigned char *data, unsigned int start, unsigned int size) __smallc __z88dk_callee;
#define extract_bits(a,b,c)  extract_bits_callee(a,b,c)
#endif

// Compare a file name in "8.3" format to a wildcard expression
__ZPROTO2(int,,wcmatch,char *,wildname,char *,filename)

// Convert a BCD encoded value to unsigned int
__ZPROTO1(unsigned int,__LIB__,,unbcd,unsigned int,value,)

#ifdef __Z88__
__ZPROTO1(int,,,system,const char *,text,)              /* should this be in the z88 library? */
#endif



#endif
