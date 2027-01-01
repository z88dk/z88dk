;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  exp10_fastcall
    EXTERN  asm_mc68882_exp10

    defc    exp10_fastcall = asm_mc68882_exp10
