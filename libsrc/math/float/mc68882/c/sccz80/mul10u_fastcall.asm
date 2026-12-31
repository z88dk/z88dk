;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  mul10u_fastcall
    EXTERN  asm_mc68882_mul10

    defc    mul10u_fastcall = asm_mc68882_mul10
