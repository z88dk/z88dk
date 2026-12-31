;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  cos_fastcall
    EXTERN  asm_mc68882_cos

    defc    cos_fastcall = asm_mc68882_cos
