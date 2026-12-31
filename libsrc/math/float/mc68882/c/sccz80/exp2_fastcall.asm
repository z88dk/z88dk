;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  exp2_fastcall
    EXTERN  asm_mc68882_exp2

    defc    exp2_fastcall = asm_mc68882_exp2
