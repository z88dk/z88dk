;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  l_f32_schar2f
    PUBLIC  l_f32_uchar2f
    PUBLIC  l_f32_sint2f
    PUBLIC  l_f32_uint2f
    PUBLIC  l_f32_slong2f
    PUBLIC  l_f32_ulong2f

    EXTERN  asm_mc68882_float8
    EXTERN  asm_mc68882_float8u
    EXTERN  asm_mc68882_float16
    EXTERN  asm_mc68882_float16u
    EXTERN  asm_mc68882_float32
    EXTERN  asm_mc68882_float32u

    defc    l_f32_schar2f = asm_mc68882_float8
    defc    l_f32_uchar2f = asm_mc68882_float8u
    defc    l_f32_sint2f  = asm_mc68882_float16
    defc    l_f32_uint2f  = asm_mc68882_float16u
    defc    l_f32_slong2f = asm_mc68882_float32
    defc    l_f32_ulong2f = asm_mc68882_float32u
