/*
 * C23 <stdbit.h>: bit and byte utilities.
 *
 * For each unsigned type there is stdc_<operation>_<suffix>(): _uc is unsigned char, _us unsigned short, _ui
 * unsigned int and _ul unsigned long. The code is assembler (libsrc/stdbit), shared by the classic and newlib
 * builds. Where the compiler has _Generic the type-generic form, stdc_<operation>(value), picks one by type; it
 * evaluates its argument once.
 *
 * The 64-bit forms (_ull) exist for the Z80 family only. sdcc takes the argument on the stack, through
 * stdc_<operation>_ull_callee(); the others pass it in the 64-bit accumulator (fastcall).
 *
 * Calling convention: the argument is passed in l, hl or dehl (fastcall), so a call to stdc_count_ones_ui() is
 * `ld hl,value / call`. sdcc names the register form stdc_<operation>_<suffix>_fastcall and a macro maps the plain name
 * to it, as <string.h> does for strlen.
 */

#ifndef __STDBIT_H__
#define __STDBIT_H__

#include <sys/compiler.h>

#define __STDC_VERSION_STDBIT_H__ 202311L

#define __STDC_ENDIAN_LITTLE__ 1234
#define __STDC_ENDIAN_BIG__    4321
#define __STDC_ENDIAN_NATIVE__ __STDC_ENDIAN_LITTLE__

#if defined(__SCCZ80) && !defined(__80CC)
#define __STDBIT_BOOL unsigned char
#else
#define __STDBIT_BOOL _Bool
#endif

#ifndef __STDC_ABI_ONLY
#ifdef __SDCC

extern unsigned int __LIB__ stdc_leading_zeros_uc_fastcall(unsigned char value) __z88dk_fastcall;
#define stdc_leading_zeros_uc(a) stdc_leading_zeros_uc_fastcall(a)
extern unsigned int __LIB__ stdc_leading_zeros_us_fastcall(unsigned short value) __z88dk_fastcall;
#define stdc_leading_zeros_us(a) stdc_leading_zeros_us_fastcall(a)
extern unsigned int __LIB__ stdc_leading_zeros_ui_fastcall(unsigned int value) __z88dk_fastcall;
#define stdc_leading_zeros_ui(a) stdc_leading_zeros_ui_fastcall(a)
extern unsigned int __LIB__ stdc_leading_zeros_ul_fastcall(unsigned long value) __z88dk_fastcall;
#define stdc_leading_zeros_ul(a) stdc_leading_zeros_ul_fastcall(a)

extern unsigned int __LIB__ stdc_leading_ones_uc_fastcall(unsigned char value) __z88dk_fastcall;
#define stdc_leading_ones_uc(a) stdc_leading_ones_uc_fastcall(a)
extern unsigned int __LIB__ stdc_leading_ones_us_fastcall(unsigned short value) __z88dk_fastcall;
#define stdc_leading_ones_us(a) stdc_leading_ones_us_fastcall(a)
extern unsigned int __LIB__ stdc_leading_ones_ui_fastcall(unsigned int value) __z88dk_fastcall;
#define stdc_leading_ones_ui(a) stdc_leading_ones_ui_fastcall(a)
extern unsigned int __LIB__ stdc_leading_ones_ul_fastcall(unsigned long value) __z88dk_fastcall;
#define stdc_leading_ones_ul(a) stdc_leading_ones_ul_fastcall(a)

extern unsigned int __LIB__ stdc_trailing_zeros_uc_fastcall(unsigned char value) __z88dk_fastcall;
#define stdc_trailing_zeros_uc(a) stdc_trailing_zeros_uc_fastcall(a)
extern unsigned int __LIB__ stdc_trailing_zeros_us_fastcall(unsigned short value) __z88dk_fastcall;
#define stdc_trailing_zeros_us(a) stdc_trailing_zeros_us_fastcall(a)
extern unsigned int __LIB__ stdc_trailing_zeros_ui_fastcall(unsigned int value) __z88dk_fastcall;
#define stdc_trailing_zeros_ui(a) stdc_trailing_zeros_ui_fastcall(a)
extern unsigned int __LIB__ stdc_trailing_zeros_ul_fastcall(unsigned long value) __z88dk_fastcall;
#define stdc_trailing_zeros_ul(a) stdc_trailing_zeros_ul_fastcall(a)

extern unsigned int __LIB__ stdc_trailing_ones_uc_fastcall(unsigned char value) __z88dk_fastcall;
#define stdc_trailing_ones_uc(a) stdc_trailing_ones_uc_fastcall(a)
extern unsigned int __LIB__ stdc_trailing_ones_us_fastcall(unsigned short value) __z88dk_fastcall;
#define stdc_trailing_ones_us(a) stdc_trailing_ones_us_fastcall(a)
extern unsigned int __LIB__ stdc_trailing_ones_ui_fastcall(unsigned int value) __z88dk_fastcall;
#define stdc_trailing_ones_ui(a) stdc_trailing_ones_ui_fastcall(a)
extern unsigned int __LIB__ stdc_trailing_ones_ul_fastcall(unsigned long value) __z88dk_fastcall;
#define stdc_trailing_ones_ul(a) stdc_trailing_ones_ul_fastcall(a)

extern unsigned int __LIB__ stdc_first_leading_zero_uc_fastcall(unsigned char value) __z88dk_fastcall;
#define stdc_first_leading_zero_uc(a) stdc_first_leading_zero_uc_fastcall(a)
extern unsigned int __LIB__ stdc_first_leading_zero_us_fastcall(unsigned short value) __z88dk_fastcall;
#define stdc_first_leading_zero_us(a) stdc_first_leading_zero_us_fastcall(a)
extern unsigned int __LIB__ stdc_first_leading_zero_ui_fastcall(unsigned int value) __z88dk_fastcall;
#define stdc_first_leading_zero_ui(a) stdc_first_leading_zero_ui_fastcall(a)
extern unsigned int __LIB__ stdc_first_leading_zero_ul_fastcall(unsigned long value) __z88dk_fastcall;
#define stdc_first_leading_zero_ul(a) stdc_first_leading_zero_ul_fastcall(a)

extern unsigned int __LIB__ stdc_first_leading_one_uc_fastcall(unsigned char value) __z88dk_fastcall;
#define stdc_first_leading_one_uc(a) stdc_first_leading_one_uc_fastcall(a)
extern unsigned int __LIB__ stdc_first_leading_one_us_fastcall(unsigned short value) __z88dk_fastcall;
#define stdc_first_leading_one_us(a) stdc_first_leading_one_us_fastcall(a)
extern unsigned int __LIB__ stdc_first_leading_one_ui_fastcall(unsigned int value) __z88dk_fastcall;
#define stdc_first_leading_one_ui(a) stdc_first_leading_one_ui_fastcall(a)
extern unsigned int __LIB__ stdc_first_leading_one_ul_fastcall(unsigned long value) __z88dk_fastcall;
#define stdc_first_leading_one_ul(a) stdc_first_leading_one_ul_fastcall(a)

extern unsigned int __LIB__ stdc_first_trailing_zero_uc_fastcall(unsigned char value) __z88dk_fastcall;
#define stdc_first_trailing_zero_uc(a) stdc_first_trailing_zero_uc_fastcall(a)
extern unsigned int __LIB__ stdc_first_trailing_zero_us_fastcall(unsigned short value) __z88dk_fastcall;
#define stdc_first_trailing_zero_us(a) stdc_first_trailing_zero_us_fastcall(a)
extern unsigned int __LIB__ stdc_first_trailing_zero_ui_fastcall(unsigned int value) __z88dk_fastcall;
#define stdc_first_trailing_zero_ui(a) stdc_first_trailing_zero_ui_fastcall(a)
extern unsigned int __LIB__ stdc_first_trailing_zero_ul_fastcall(unsigned long value) __z88dk_fastcall;
#define stdc_first_trailing_zero_ul(a) stdc_first_trailing_zero_ul_fastcall(a)

extern unsigned int __LIB__ stdc_first_trailing_one_uc_fastcall(unsigned char value) __z88dk_fastcall;
#define stdc_first_trailing_one_uc(a) stdc_first_trailing_one_uc_fastcall(a)
extern unsigned int __LIB__ stdc_first_trailing_one_us_fastcall(unsigned short value) __z88dk_fastcall;
#define stdc_first_trailing_one_us(a) stdc_first_trailing_one_us_fastcall(a)
extern unsigned int __LIB__ stdc_first_trailing_one_ui_fastcall(unsigned int value) __z88dk_fastcall;
#define stdc_first_trailing_one_ui(a) stdc_first_trailing_one_ui_fastcall(a)
extern unsigned int __LIB__ stdc_first_trailing_one_ul_fastcall(unsigned long value) __z88dk_fastcall;
#define stdc_first_trailing_one_ul(a) stdc_first_trailing_one_ul_fastcall(a)

extern unsigned int __LIB__ stdc_count_zeros_uc_fastcall(unsigned char value) __z88dk_fastcall;
#define stdc_count_zeros_uc(a) stdc_count_zeros_uc_fastcall(a)
extern unsigned int __LIB__ stdc_count_zeros_us_fastcall(unsigned short value) __z88dk_fastcall;
#define stdc_count_zeros_us(a) stdc_count_zeros_us_fastcall(a)
extern unsigned int __LIB__ stdc_count_zeros_ui_fastcall(unsigned int value) __z88dk_fastcall;
#define stdc_count_zeros_ui(a) stdc_count_zeros_ui_fastcall(a)
extern unsigned int __LIB__ stdc_count_zeros_ul_fastcall(unsigned long value) __z88dk_fastcall;
#define stdc_count_zeros_ul(a) stdc_count_zeros_ul_fastcall(a)

extern unsigned int __LIB__ stdc_count_ones_uc_fastcall(unsigned char value) __z88dk_fastcall;
#define stdc_count_ones_uc(a) stdc_count_ones_uc_fastcall(a)
extern unsigned int __LIB__ stdc_count_ones_us_fastcall(unsigned short value) __z88dk_fastcall;
#define stdc_count_ones_us(a) stdc_count_ones_us_fastcall(a)
extern unsigned int __LIB__ stdc_count_ones_ui_fastcall(unsigned int value) __z88dk_fastcall;
#define stdc_count_ones_ui(a) stdc_count_ones_ui_fastcall(a)
extern unsigned int __LIB__ stdc_count_ones_ul_fastcall(unsigned long value) __z88dk_fastcall;
#define stdc_count_ones_ul(a) stdc_count_ones_ul_fastcall(a)

extern __STDBIT_BOOL __LIB__ stdc_has_single_bit_uc_fastcall(unsigned char value) __z88dk_fastcall;
#define stdc_has_single_bit_uc(a) stdc_has_single_bit_uc_fastcall(a)
extern __STDBIT_BOOL __LIB__ stdc_has_single_bit_us_fastcall(unsigned short value) __z88dk_fastcall;
#define stdc_has_single_bit_us(a) stdc_has_single_bit_us_fastcall(a)
extern __STDBIT_BOOL __LIB__ stdc_has_single_bit_ui_fastcall(unsigned int value) __z88dk_fastcall;
#define stdc_has_single_bit_ui(a) stdc_has_single_bit_ui_fastcall(a)
extern __STDBIT_BOOL __LIB__ stdc_has_single_bit_ul_fastcall(unsigned long value) __z88dk_fastcall;
#define stdc_has_single_bit_ul(a) stdc_has_single_bit_ul_fastcall(a)

extern unsigned int __LIB__ stdc_bit_width_uc_fastcall(unsigned char value) __z88dk_fastcall;
#define stdc_bit_width_uc(a) stdc_bit_width_uc_fastcall(a)
extern unsigned int __LIB__ stdc_bit_width_us_fastcall(unsigned short value) __z88dk_fastcall;
#define stdc_bit_width_us(a) stdc_bit_width_us_fastcall(a)
extern unsigned int __LIB__ stdc_bit_width_ui_fastcall(unsigned int value) __z88dk_fastcall;
#define stdc_bit_width_ui(a) stdc_bit_width_ui_fastcall(a)
extern unsigned int __LIB__ stdc_bit_width_ul_fastcall(unsigned long value) __z88dk_fastcall;
#define stdc_bit_width_ul(a) stdc_bit_width_ul_fastcall(a)

extern unsigned char __LIB__ stdc_bit_floor_uc_fastcall(unsigned char value) __z88dk_fastcall;
#define stdc_bit_floor_uc(a) stdc_bit_floor_uc_fastcall(a)
extern unsigned short __LIB__ stdc_bit_floor_us_fastcall(unsigned short value) __z88dk_fastcall;
#define stdc_bit_floor_us(a) stdc_bit_floor_us_fastcall(a)
extern unsigned int __LIB__ stdc_bit_floor_ui_fastcall(unsigned int value) __z88dk_fastcall;
#define stdc_bit_floor_ui(a) stdc_bit_floor_ui_fastcall(a)
extern unsigned long __LIB__ stdc_bit_floor_ul_fastcall(unsigned long value) __z88dk_fastcall;
#define stdc_bit_floor_ul(a) stdc_bit_floor_ul_fastcall(a)

extern unsigned char __LIB__ stdc_bit_ceil_uc_fastcall(unsigned char value) __z88dk_fastcall;
#define stdc_bit_ceil_uc(a) stdc_bit_ceil_uc_fastcall(a)
extern unsigned short __LIB__ stdc_bit_ceil_us_fastcall(unsigned short value) __z88dk_fastcall;
#define stdc_bit_ceil_us(a) stdc_bit_ceil_us_fastcall(a)
extern unsigned int __LIB__ stdc_bit_ceil_ui_fastcall(unsigned int value) __z88dk_fastcall;
#define stdc_bit_ceil_ui(a) stdc_bit_ceil_ui_fastcall(a)
extern unsigned long __LIB__ stdc_bit_ceil_ul_fastcall(unsigned long value) __z88dk_fastcall;
#define stdc_bit_ceil_ul(a) stdc_bit_ceil_ul_fastcall(a)

#else

extern unsigned int __LIB__ stdc_leading_zeros_uc(unsigned char value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_leading_zeros_uc_fastcall(unsigned char value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_leading_zeros_us(unsigned short value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_leading_zeros_us_fastcall(unsigned short value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_leading_zeros_ui(unsigned int value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_leading_zeros_ui_fastcall(unsigned int value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_leading_zeros_ul(unsigned long value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_leading_zeros_ul_fastcall(unsigned long value) __z88dk_fastcall;

extern unsigned int __LIB__ stdc_leading_ones_uc(unsigned char value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_leading_ones_uc_fastcall(unsigned char value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_leading_ones_us(unsigned short value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_leading_ones_us_fastcall(unsigned short value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_leading_ones_ui(unsigned int value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_leading_ones_ui_fastcall(unsigned int value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_leading_ones_ul(unsigned long value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_leading_ones_ul_fastcall(unsigned long value) __z88dk_fastcall;

extern unsigned int __LIB__ stdc_trailing_zeros_uc(unsigned char value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_trailing_zeros_uc_fastcall(unsigned char value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_trailing_zeros_us(unsigned short value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_trailing_zeros_us_fastcall(unsigned short value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_trailing_zeros_ui(unsigned int value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_trailing_zeros_ui_fastcall(unsigned int value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_trailing_zeros_ul(unsigned long value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_trailing_zeros_ul_fastcall(unsigned long value) __z88dk_fastcall;

extern unsigned int __LIB__ stdc_trailing_ones_uc(unsigned char value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_trailing_ones_uc_fastcall(unsigned char value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_trailing_ones_us(unsigned short value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_trailing_ones_us_fastcall(unsigned short value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_trailing_ones_ui(unsigned int value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_trailing_ones_ui_fastcall(unsigned int value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_trailing_ones_ul(unsigned long value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_trailing_ones_ul_fastcall(unsigned long value) __z88dk_fastcall;

extern unsigned int __LIB__ stdc_first_leading_zero_uc(unsigned char value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_leading_zero_uc_fastcall(unsigned char value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_leading_zero_us(unsigned short value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_leading_zero_us_fastcall(unsigned short value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_leading_zero_ui(unsigned int value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_leading_zero_ui_fastcall(unsigned int value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_leading_zero_ul(unsigned long value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_leading_zero_ul_fastcall(unsigned long value) __z88dk_fastcall;

extern unsigned int __LIB__ stdc_first_leading_one_uc(unsigned char value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_leading_one_uc_fastcall(unsigned char value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_leading_one_us(unsigned short value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_leading_one_us_fastcall(unsigned short value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_leading_one_ui(unsigned int value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_leading_one_ui_fastcall(unsigned int value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_leading_one_ul(unsigned long value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_leading_one_ul_fastcall(unsigned long value) __z88dk_fastcall;

extern unsigned int __LIB__ stdc_first_trailing_zero_uc(unsigned char value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_trailing_zero_uc_fastcall(unsigned char value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_trailing_zero_us(unsigned short value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_trailing_zero_us_fastcall(unsigned short value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_trailing_zero_ui(unsigned int value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_trailing_zero_ui_fastcall(unsigned int value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_trailing_zero_ul(unsigned long value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_trailing_zero_ul_fastcall(unsigned long value) __z88dk_fastcall;

extern unsigned int __LIB__ stdc_first_trailing_one_uc(unsigned char value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_trailing_one_uc_fastcall(unsigned char value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_trailing_one_us(unsigned short value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_trailing_one_us_fastcall(unsigned short value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_trailing_one_ui(unsigned int value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_trailing_one_ui_fastcall(unsigned int value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_trailing_one_ul(unsigned long value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_first_trailing_one_ul_fastcall(unsigned long value) __z88dk_fastcall;

extern unsigned int __LIB__ stdc_count_zeros_uc(unsigned char value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_count_zeros_uc_fastcall(unsigned char value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_count_zeros_us(unsigned short value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_count_zeros_us_fastcall(unsigned short value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_count_zeros_ui(unsigned int value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_count_zeros_ui_fastcall(unsigned int value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_count_zeros_ul(unsigned long value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_count_zeros_ul_fastcall(unsigned long value) __z88dk_fastcall;

extern unsigned int __LIB__ stdc_count_ones_uc(unsigned char value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_count_ones_uc_fastcall(unsigned char value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_count_ones_us(unsigned short value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_count_ones_us_fastcall(unsigned short value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_count_ones_ui(unsigned int value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_count_ones_ui_fastcall(unsigned int value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_count_ones_ul(unsigned long value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_count_ones_ul_fastcall(unsigned long value) __z88dk_fastcall;

extern __STDBIT_BOOL __LIB__ stdc_has_single_bit_uc(unsigned char value) __smallc __z88dk_fastcall;
extern __STDBIT_BOOL __LIB__ stdc_has_single_bit_uc_fastcall(unsigned char value) __z88dk_fastcall;
extern __STDBIT_BOOL __LIB__ stdc_has_single_bit_us(unsigned short value) __smallc __z88dk_fastcall;
extern __STDBIT_BOOL __LIB__ stdc_has_single_bit_us_fastcall(unsigned short value) __z88dk_fastcall;
extern __STDBIT_BOOL __LIB__ stdc_has_single_bit_ui(unsigned int value) __smallc __z88dk_fastcall;
extern __STDBIT_BOOL __LIB__ stdc_has_single_bit_ui_fastcall(unsigned int value) __z88dk_fastcall;
extern __STDBIT_BOOL __LIB__ stdc_has_single_bit_ul(unsigned long value) __smallc __z88dk_fastcall;
extern __STDBIT_BOOL __LIB__ stdc_has_single_bit_ul_fastcall(unsigned long value) __z88dk_fastcall;

extern unsigned int __LIB__ stdc_bit_width_uc(unsigned char value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_bit_width_uc_fastcall(unsigned char value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_bit_width_us(unsigned short value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_bit_width_us_fastcall(unsigned short value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_bit_width_ui(unsigned int value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_bit_width_ui_fastcall(unsigned int value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_bit_width_ul(unsigned long value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_bit_width_ul_fastcall(unsigned long value) __z88dk_fastcall;

extern unsigned char __LIB__ stdc_bit_floor_uc(unsigned char value) __smallc __z88dk_fastcall;
extern unsigned char __LIB__ stdc_bit_floor_uc_fastcall(unsigned char value) __z88dk_fastcall;
extern unsigned short __LIB__ stdc_bit_floor_us(unsigned short value) __smallc __z88dk_fastcall;
extern unsigned short __LIB__ stdc_bit_floor_us_fastcall(unsigned short value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_bit_floor_ui(unsigned int value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_bit_floor_ui_fastcall(unsigned int value) __z88dk_fastcall;
extern unsigned long __LIB__ stdc_bit_floor_ul(unsigned long value) __smallc __z88dk_fastcall;
extern unsigned long __LIB__ stdc_bit_floor_ul_fastcall(unsigned long value) __z88dk_fastcall;

extern unsigned char __LIB__ stdc_bit_ceil_uc(unsigned char value) __smallc __z88dk_fastcall;
extern unsigned char __LIB__ stdc_bit_ceil_uc_fastcall(unsigned char value) __z88dk_fastcall;
extern unsigned short __LIB__ stdc_bit_ceil_us(unsigned short value) __smallc __z88dk_fastcall;
extern unsigned short __LIB__ stdc_bit_ceil_us_fastcall(unsigned short value) __z88dk_fastcall;
extern unsigned int __LIB__ stdc_bit_ceil_ui(unsigned int value) __smallc __z88dk_fastcall;
extern unsigned int __LIB__ stdc_bit_ceil_ui_fastcall(unsigned int value) __z88dk_fastcall;
extern unsigned long __LIB__ stdc_bit_ceil_ul(unsigned long value) __smallc __z88dk_fastcall;
extern unsigned long __LIB__ stdc_bit_ceil_ul_fastcall(unsigned long value) __z88dk_fastcall;

#endif

/* 64-bit: the Z80 family only. A 64-bit value is held in registers there and in memory on the others. */
#if !defined(__8080) && !defined(__8085) && !defined(__VM1) && !defined(__GBZ80)

#define __STDBIT_ULL 1

#ifdef __SDCC
extern unsigned int __LIB__ stdc_leading_zeros_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_leading_zeros_ull(a) stdc_leading_zeros_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_leading_zeros_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_leading_zeros_ull(a) stdc_leading_zeros_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int __LIB__ stdc_leading_ones_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_leading_ones_ull(a) stdc_leading_ones_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_leading_ones_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_leading_ones_ull(a) stdc_leading_ones_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int __LIB__ stdc_trailing_zeros_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_trailing_zeros_ull(a) stdc_trailing_zeros_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_trailing_zeros_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_trailing_zeros_ull(a) stdc_trailing_zeros_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int __LIB__ stdc_trailing_ones_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_trailing_ones_ull(a) stdc_trailing_ones_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_trailing_ones_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_trailing_ones_ull(a) stdc_trailing_ones_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int __LIB__ stdc_first_leading_zero_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_first_leading_zero_ull(a) stdc_first_leading_zero_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_first_leading_zero_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_first_leading_zero_ull(a) stdc_first_leading_zero_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int __LIB__ stdc_first_leading_one_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_first_leading_one_ull(a) stdc_first_leading_one_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_first_leading_one_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_first_leading_one_ull(a) stdc_first_leading_one_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int __LIB__ stdc_first_trailing_zero_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_first_trailing_zero_ull(a) stdc_first_trailing_zero_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_first_trailing_zero_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_first_trailing_zero_ull(a) stdc_first_trailing_zero_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int __LIB__ stdc_first_trailing_one_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_first_trailing_one_ull(a) stdc_first_trailing_one_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_first_trailing_one_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_first_trailing_one_ull(a) stdc_first_trailing_one_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int __LIB__ stdc_count_zeros_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_count_zeros_ull(a) stdc_count_zeros_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_count_zeros_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_count_zeros_ull(a) stdc_count_zeros_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int __LIB__ stdc_count_ones_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_count_ones_ull(a) stdc_count_ones_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_count_ones_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_count_ones_ull(a) stdc_count_ones_ull_fastcall(a)
#endif
#ifdef __SDCC
extern __STDBIT_BOOL __LIB__ stdc_has_single_bit_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_has_single_bit_ull(a) stdc_has_single_bit_ull_callee(a)
#else
extern __STDBIT_BOOL __LIB__ stdc_has_single_bit_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_has_single_bit_ull(a) stdc_has_single_bit_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned int __LIB__ stdc_bit_width_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_bit_width_ull(a) stdc_bit_width_ull_callee(a)
#else
extern unsigned int __LIB__ stdc_bit_width_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_bit_width_ull(a) stdc_bit_width_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned long long __LIB__ stdc_bit_floor_ull_callee(unsigned long long value) __z88dk_callee;
#define stdc_bit_floor_ull(a) stdc_bit_floor_ull_callee(a)
#else
extern unsigned long long __LIB__ stdc_bit_floor_ull_fastcall(unsigned long long value) __z88dk_fastcall;
#define stdc_bit_floor_ull(a) stdc_bit_floor_ull_fastcall(a)
#endif
#ifdef __SDCC
extern unsigned long long __LIB__ stdc_bit_ceil_ull_callee(unsigned long long value) __z88dk_callee;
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

#define __STDBIT_GENERIC(op, value) _Generic((value), \
    unsigned char: op##_uc##_fastcall, unsigned short: op##_us##_fastcall, \
    unsigned int: op##_ui##_fastcall, unsigned long: op##_ul##_fastcall \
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
