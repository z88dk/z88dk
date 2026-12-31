;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  sqrt_fastcall
    EXTERN  asm_mc68882_sqrt

    defc    sqrt_fastcall = asm_mc68882_sqrt
