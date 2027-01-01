;
; asm_mc68882_fmin_callee - the smaller of two floats
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_fmin_callee

    EXTERN  asm_mc68882_select_callee

    ; enter : stack = IEEE float left, ret
    ;         dehl = IEEE float right
    ;
    ; exit  : dehl = the smaller, or the other one if one is a NaN
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.asm_mc68882_fmin_callee
    ld a,__FPU_CMP_LT|__FPU_CMP_EQ
    jp asm_mc68882_select_callee
