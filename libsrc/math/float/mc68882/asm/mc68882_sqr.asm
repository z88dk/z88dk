;
; asm_mc68882_sqr - square
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_sqr

    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_finish
    EXTERN  asm_mc68882_nan

    ; enter : dehl = IEEE float x
    ;
    ; exit  : dehl = x * x
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_sqr
    ld c,__FPU_OP_FMOVE
    call asm_mc68882_fload
    jp C,asm_mc68882_nan
    ld hl,sqr_commands
    jp asm_mc68882_finish

    SECTION rodata_fp_mc68882

.sqr_commands
    defw __FPU_FP0_FP0|__FPU_OP_FMUL
    defw 0
