;
; asm_mc68882_sqrt - square root
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_sqrt

    EXTERN  asm_mc68882_unary

    ; enter : dehl = IEEE float
    ;
    ; exit  : dehl = square root
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_sqrt
    ld c,__FPU_OP_FSQRT
    jp asm_mc68882_unary
