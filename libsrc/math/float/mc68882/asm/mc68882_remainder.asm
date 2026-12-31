;
; asm_mc68882_remainder_callee - remainder of left / right, the quotient taken to the nearest integer
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_remainder_callee

    EXTERN  asm_mc68882_binary_callee

    ; enter : stack = IEEE float left, ret
    ;         dehl = IEEE float right
    ;
    ; exit  : dehl = remainder
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.asm_mc68882_remainder_callee
    ld a,__FPU_OP_FREM
    jp asm_mc68882_binary_callee
