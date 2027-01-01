;
; asm_mc68882_mul10 - multiply by 10
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_mul10

    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_unary
    EXTERN  asm_mc68882_nan

    ; enter : dehl = IEEE float x
    ;
    ; exit  : dehl = x * 10
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_mul10
    ld c,__FPU_OP_FMOVE
    call asm_mc68882_fload
    jp C,asm_mc68882_nan
    ld de,0x4120
    ld hl,0
    ld c,__FPU_OP_FMUL
    jp asm_mc68882_unary
