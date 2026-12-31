;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  l_f32_ldexp
    EXTERN  asm_mc68882_ldexp

    defc    l_f32_ldexp = asm_mc68882_ldexp
