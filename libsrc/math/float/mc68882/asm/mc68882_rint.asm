;
; asm_mc68882_rint - nearest integer, halves go to the even one
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_rint

    EXTERN  asm_mc68882_unary

    ; enter : dehl = IEEE float
    ;
    ; exit  : dehl = nearest integer, halves go to the even one
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_rint
    ld c,__FPU_OP_FINT
    jp asm_mc68882_unary
