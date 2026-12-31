;
; asm_mc68882_cosh - hyperbolic cosine
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_cosh

    EXTERN  asm_mc68882_unary

    ; enter : dehl = IEEE float
    ;
    ; exit  : dehl = hyperbolic cosine
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_cosh
    ld c,__FPU_OP_FCOSH
    jp asm_mc68882_unary
