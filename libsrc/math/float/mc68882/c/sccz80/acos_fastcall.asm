;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  acos_fastcall
    EXTERN  asm_mc68882_acos

    defc    acos_fastcall = asm_mc68882_acos
