;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  trunc_fastcall
    EXTERN  asm_mc68882_trunc

    defc    trunc_fastcall = asm_mc68882_trunc
