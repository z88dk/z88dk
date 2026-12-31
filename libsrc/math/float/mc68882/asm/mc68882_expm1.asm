;
; asm_mc68882_expm1 - e^x - 1
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_expm1

    EXTERN  asm_mc68882_unary

    ; enter : dehl = IEEE float
    ;
    ; exit  : dehl = e^x - 1
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_expm1
    ld c,__FPU_OP_FETOXM1
    jp asm_mc68882_unary
