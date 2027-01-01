;
; asm_mc68882_exp10 - 10^x
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_exp10

    EXTERN  asm_mc68882_unary

    ; enter : dehl = IEEE float
    ;
    ; exit  : dehl = 10^x
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_exp10
    ld c,__FPU_OP_FTENTOX
    jp asm_mc68882_unary
