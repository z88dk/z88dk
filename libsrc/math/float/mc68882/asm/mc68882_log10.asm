;
; asm_mc68882_log10 - base 10 logarithm
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_log10

    EXTERN  asm_mc68882_unary

    ; enter : dehl = IEEE float
    ;
    ; exit  : dehl = base 10 logarithm
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_log10
    ld c,__FPU_OP_FLOG10
    jp asm_mc68882_unary
