;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  l_f32_ge

    EXTERN  asm_mc68882_compare_callee
    EXTERN  l_mc68882_bool

    ; enter : stack = left, ret
    ;         dehl = right

.l_f32_ge
    call asm_mc68882_compare_callee
    and __FPU_CMP_GT|__FPU_CMP_EQ
    jp l_mc68882_bool
