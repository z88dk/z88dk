;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  l_f32_f2sint
    PUBLIC  l_f32_f2uint
    PUBLIC  l_f32_f2slong
    PUBLIC  l_f32_f2ulong

    EXTERN  asm_mc68882_f2slong
    EXTERN  asm_mc68882_f2ulong

    defc    l_f32_f2sint  = asm_mc68882_f2slong     ; hl = int
    defc    l_f32_f2uint  = asm_mc68882_f2slong
    defc    l_f32_f2slong = asm_mc68882_f2slong
    defc    l_f32_f2ulong = asm_mc68882_f2ulong
