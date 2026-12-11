include(__link__.m4)

#ifndef __STDBIT_H__
#define __STDBIT_H__

#include <stddef.h>
#include <stdbool.h>

/* C23 bit and byte utilities. For each unsigned type there is stdc_NAME_SUFFIX(): uc is unsigned char, us
   unsigned short, ui unsigned int, ul unsigned long and ull unsigned long long. The code is in libsrc/stdbit.
   Where the compiler has _Generic, stdc_NAME(value) picks one by type and evaluates its argument once. */

#define __STDC_VERSION_STDBIT_H__ 202311L

#define __STDC_ENDIAN_LITTLE__ 1234
#define __STDC_ENDIAN_BIG__    4321
#define __STDC_ENDIAN_NATIVE__ __STDC_ENDIAN_LITTLE__

__DPROTO(`d,e',`d,e',unsigned int,,stdc_leading_zeros_uc,unsigned char value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_leading_zeros_us,unsigned short value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_leading_zeros_ui,unsigned int value)
__DPROTO(,,unsigned int,,stdc_leading_zeros_ul,unsigned long value)

__DPROTO(`d,e',`d,e',unsigned int,,stdc_leading_ones_uc,unsigned char value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_leading_ones_us,unsigned short value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_leading_ones_ui,unsigned int value)
__DPROTO(,,unsigned int,,stdc_leading_ones_ul,unsigned long value)

__DPROTO(`d,e',`d,e',unsigned int,,stdc_trailing_zeros_uc,unsigned char value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_trailing_zeros_us,unsigned short value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_trailing_zeros_ui,unsigned int value)
__DPROTO(,,unsigned int,,stdc_trailing_zeros_ul,unsigned long value)

__DPROTO(`d,e',`d,e',unsigned int,,stdc_trailing_ones_uc,unsigned char value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_trailing_ones_us,unsigned short value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_trailing_ones_ui,unsigned int value)
__DPROTO(,,unsigned int,,stdc_trailing_ones_ul,unsigned long value)

__DPROTO(`d,e',`d,e',unsigned int,,stdc_first_leading_zero_uc,unsigned char value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_first_leading_zero_us,unsigned short value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_first_leading_zero_ui,unsigned int value)
__DPROTO(,,unsigned int,,stdc_first_leading_zero_ul,unsigned long value)

__DPROTO(`d,e',`d,e',unsigned int,,stdc_first_leading_one_uc,unsigned char value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_first_leading_one_us,unsigned short value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_first_leading_one_ui,unsigned int value)
__DPROTO(,,unsigned int,,stdc_first_leading_one_ul,unsigned long value)

__DPROTO(`d,e',`d,e',unsigned int,,stdc_first_trailing_zero_uc,unsigned char value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_first_trailing_zero_us,unsigned short value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_first_trailing_zero_ui,unsigned int value)
__DPROTO(,,unsigned int,,stdc_first_trailing_zero_ul,unsigned long value)

__DPROTO(`d,e',`d,e',unsigned int,,stdc_first_trailing_one_uc,unsigned char value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_first_trailing_one_us,unsigned short value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_first_trailing_one_ui,unsigned int value)
__DPROTO(,,unsigned int,,stdc_first_trailing_one_ul,unsigned long value)

__DPROTO(`d,e',`d,e',unsigned int,,stdc_count_zeros_uc,unsigned char value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_count_zeros_us,unsigned short value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_count_zeros_ui,unsigned int value)
__DPROTO(,,unsigned int,,stdc_count_zeros_ul,unsigned long value)

__DPROTO(`d,e',`d,e',unsigned int,,stdc_count_ones_uc,unsigned char value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_count_ones_us,unsigned short value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_count_ones_ui,unsigned int value)
__DPROTO(,,unsigned int,,stdc_count_ones_ul,unsigned long value)

__DPROTO(`d,e',`d,e',_Bool,,stdc_has_single_bit_uc,unsigned char value)
__DPROTO(`d,e',`d,e',_Bool,,stdc_has_single_bit_us,unsigned short value)
__DPROTO(`d,e',`d,e',_Bool,,stdc_has_single_bit_ui,unsigned int value)
__DPROTO(,,_Bool,,stdc_has_single_bit_ul,unsigned long value)

__DPROTO(`d,e',`d,e',unsigned int,,stdc_bit_width_uc,unsigned char value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_bit_width_us,unsigned short value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_bit_width_ui,unsigned int value)
__DPROTO(,,unsigned int,,stdc_bit_width_ul,unsigned long value)

__DPROTO(`d,e',`d,e',unsigned char,,stdc_bit_floor_uc,unsigned char value)
__DPROTO(`d,e',`d,e',unsigned short,,stdc_bit_floor_us,unsigned short value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_bit_floor_ui,unsigned int value)
__DPROTO(,,unsigned long,,stdc_bit_floor_ul,unsigned long value)

__DPROTO(`d,e',`d,e',unsigned char,,stdc_bit_ceil_uc,unsigned char value)
__DPROTO(`d,e',`d,e',unsigned short,,stdc_bit_ceil_us,unsigned short value)
__DPROTO(`d,e',`d,e',unsigned int,,stdc_bit_ceil_ui,unsigned int value)
__DPROTO(,,unsigned long,,stdc_bit_ceil_ul,unsigned long value)

/* The 64-bit forms are for the Z80 family. A 64-bit value is held in registers there and in memory on the others. */

#if !defined(__8080) && !defined(__8085) && !defined(__VM1) && !defined(__GBZ80)

#if defined(__SDCC) || defined(__SCCZ80)

#define __STDBIT_ULL 1

#ifdef __SDCC
extern unsigned int stdc_leading_zeros_ull(unsigned long long value);
extern unsigned int stdc_leading_zeros_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_leading_zeros_ull(a) stdc_leading_zeros_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_leading_zeros_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_leading_zeros_ull(a) stdc_leading_zeros_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int stdc_leading_ones_ull(unsigned long long value);
extern unsigned int stdc_leading_ones_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_leading_ones_ull(a) stdc_leading_ones_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_leading_ones_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_leading_ones_ull(a) stdc_leading_ones_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int stdc_trailing_zeros_ull(unsigned long long value);
extern unsigned int stdc_trailing_zeros_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_trailing_zeros_ull(a) stdc_trailing_zeros_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_trailing_zeros_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_trailing_zeros_ull(a) stdc_trailing_zeros_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int stdc_trailing_ones_ull(unsigned long long value);
extern unsigned int stdc_trailing_ones_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_trailing_ones_ull(a) stdc_trailing_ones_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_trailing_ones_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_trailing_ones_ull(a) stdc_trailing_ones_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int stdc_first_leading_zero_ull(unsigned long long value);
extern unsigned int stdc_first_leading_zero_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_first_leading_zero_ull(a) stdc_first_leading_zero_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_first_leading_zero_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_first_leading_zero_ull(a) stdc_first_leading_zero_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int stdc_first_leading_one_ull(unsigned long long value);
extern unsigned int stdc_first_leading_one_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_first_leading_one_ull(a) stdc_first_leading_one_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_first_leading_one_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_first_leading_one_ull(a) stdc_first_leading_one_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int stdc_first_trailing_zero_ull(unsigned long long value);
extern unsigned int stdc_first_trailing_zero_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_first_trailing_zero_ull(a) stdc_first_trailing_zero_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_first_trailing_zero_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_first_trailing_zero_ull(a) stdc_first_trailing_zero_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int stdc_first_trailing_one_ull(unsigned long long value);
extern unsigned int stdc_first_trailing_one_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_first_trailing_one_ull(a) stdc_first_trailing_one_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_first_trailing_one_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_first_trailing_one_ull(a) stdc_first_trailing_one_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int stdc_count_zeros_ull(unsigned long long value);
extern unsigned int stdc_count_zeros_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_count_zeros_ull(a) stdc_count_zeros_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_count_zeros_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_count_zeros_ull(a) stdc_count_zeros_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int stdc_count_ones_ull(unsigned long long value);
extern unsigned int stdc_count_ones_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_count_ones_ull(a) stdc_count_ones_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_count_ones_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_count_ones_ull(a) stdc_count_ones_ull_fastcall(a)
#endif
#ifdef __SDCC
extern _Bool stdc_has_single_bit_ull(unsigned long long value);
extern _Bool stdc_has_single_bit_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_has_single_bit_ull(a) stdc_has_single_bit_ull_callee(a)
#else
extern _Bool __LIB__ stdc_has_single_bit_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_has_single_bit_ull(a) stdc_has_single_bit_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int stdc_bit_width_ull(unsigned long long value);
extern unsigned int stdc_bit_width_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_bit_width_ull(a) stdc_bit_width_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_bit_width_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_bit_width_ull(a) stdc_bit_width_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned long long stdc_bit_floor_ull(unsigned long long value);
extern unsigned long long stdc_bit_floor_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_bit_floor_ull(a) stdc_bit_floor_ull_callee(a)
#else
extern unsigned long long __LIB__ stdc_bit_floor_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_bit_floor_ull(a) stdc_bit_floor_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned long long stdc_bit_ceil_ull(unsigned long long value);
extern unsigned long long stdc_bit_ceil_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_bit_ceil_ull(a) stdc_bit_ceil_ull_callee(a)
#else
extern unsigned long long __LIB__ stdc_bit_ceil_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_bit_ceil_ull(a) stdc_bit_ceil_ull_fastcall(a)
#endif

#endif

#endif

/* The type-generic forms. */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L

#ifdef __STDBIT_ULL
#ifdef __SDCC
#define __STDBIT_ULL_CASE(op) , unsigned long long: op##_ull##_callee
#else
#define __STDBIT_ULL_CASE(op) , unsigned long long: op##_ull##_fastcall
#endif
#else
#define __STDBIT_ULL_CASE(op)
#endif

/* sccz80 declares the register form under the plain name; the others have a _fastcall name for it. */
#ifdef __SCCZ80
#define __STDBIT_NAME(op, sfx) op##_##sfx
#else
#define __STDBIT_NAME(op, sfx) op##_##sfx##_fastcall
#endif

#define __STDBIT_GENERIC(op, value) _Generic((value), \
    unsigned char: __STDBIT_NAME(op, uc), unsigned short: __STDBIT_NAME(op, us), \
    unsigned int: __STDBIT_NAME(op, ui), unsigned long: __STDBIT_NAME(op, ul) \
    __STDBIT_ULL_CASE(op))(value)

#define stdc_leading_zeros(value) __STDBIT_GENERIC(stdc_leading_zeros, value)
#define stdc_leading_ones(value) __STDBIT_GENERIC(stdc_leading_ones, value)
#define stdc_trailing_zeros(value) __STDBIT_GENERIC(stdc_trailing_zeros, value)
#define stdc_trailing_ones(value) __STDBIT_GENERIC(stdc_trailing_ones, value)
#define stdc_first_leading_zero(value) __STDBIT_GENERIC(stdc_first_leading_zero, value)
#define stdc_first_leading_one(value) __STDBIT_GENERIC(stdc_first_leading_one, value)
#define stdc_first_trailing_zero(value) __STDBIT_GENERIC(stdc_first_trailing_zero, value)
#define stdc_first_trailing_one(value) __STDBIT_GENERIC(stdc_first_trailing_one, value)
#define stdc_count_zeros(value) __STDBIT_GENERIC(stdc_count_zeros, value)
#define stdc_count_ones(value) __STDBIT_GENERIC(stdc_count_ones, value)
#define stdc_has_single_bit(value) __STDBIT_GENERIC(stdc_has_single_bit, value)
#define stdc_bit_width(value) __STDBIT_GENERIC(stdc_bit_width, value)
#define stdc_bit_floor(value) __STDBIT_GENERIC(stdc_bit_floor, value)
#define stdc_bit_ceil(value) __STDBIT_GENERIC(stdc_bit_ceil, value)

#endif

#endif
