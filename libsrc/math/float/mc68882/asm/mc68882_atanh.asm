;
; asm_mc68882_atanh - inverse hyperbolic tangent
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_atanh

    EXTERN  asm_mc68882_unary

    ; enter : dehl = IEEE float
    ;
    ; exit  : dehl = inverse hyperbolic tangent
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_atanh
    ld c,__FPU_OP_FATANH
    jp asm_mc68882_unary
