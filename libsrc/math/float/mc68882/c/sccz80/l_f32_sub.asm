;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  l_f32_sub
    EXTERN  asm_mc68882_fsub_callee

    defc    l_f32_sub = asm_mc68882_fsub_callee
