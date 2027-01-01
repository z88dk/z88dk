;
; asm_mc68882_fadd_callee - left + right
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_fadd_callee

    EXTERN  asm_mc68882_binary_callee

    ; enter : stack = IEEE float left, ret
    ;         dehl = IEEE float right
    ;
    ; exit  : dehl = left + right
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.asm_mc68882_fadd_callee
    ld a,__FPU_OP_FADD
    jp asm_mc68882_binary_callee
