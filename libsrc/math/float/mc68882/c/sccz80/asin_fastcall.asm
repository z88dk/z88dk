;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  asin_fastcall
    EXTERN  asm_mc68882_asin

    defc    asin_fastcall = asm_mc68882_asin
