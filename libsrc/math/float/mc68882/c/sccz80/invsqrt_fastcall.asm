;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  invsqrt_fastcall
    EXTERN  asm_mc68882_invsqrt

    defc    invsqrt_fastcall = asm_mc68882_invsqrt
