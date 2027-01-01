;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  l_f32_div
    EXTERN  asm_mc68882_fdiv_callee

    defc    l_f32_div = asm_mc68882_fdiv_callee
