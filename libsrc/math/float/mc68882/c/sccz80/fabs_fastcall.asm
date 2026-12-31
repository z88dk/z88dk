;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  fabs_fastcall
    EXTERN  asm_mc68882_fabs

    defc    fabs_fastcall = asm_mc68882_fabs
