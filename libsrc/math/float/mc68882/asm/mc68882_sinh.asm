;
; asm_mc68882_sinh - hyperbolic sine
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_sinh

    EXTERN  asm_mc68882_unary

    ; enter : dehl = IEEE float
    ;
    ; exit  : dehl = hyperbolic sine
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_sinh
    ld c,__FPU_OP_FSINH
    jp asm_mc68882_unary
