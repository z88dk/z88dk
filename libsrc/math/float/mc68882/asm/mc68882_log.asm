;
; asm_mc68882_log - natural logarithm
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_log

    EXTERN  asm_mc68882_unary

    ; enter : dehl = IEEE float
    ;
    ; exit  : dehl = natural logarithm
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_log
    ld c,__FPU_OP_FLOGN
    jp asm_mc68882_unary
