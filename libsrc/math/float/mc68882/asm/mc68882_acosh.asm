;
; asm_mc68882_acosh - inverse hyperbolic cosine
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_acosh

    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_finish
    EXTERN  asm_mc68882_nan

    ; This is log(x + sqrt(x^2 - 1)). Below 1 the square root is a NaN.
    ;
    ; enter : dehl = IEEE float x
    ;
    ; exit  : dehl = acosh(x)
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_acosh
    bit 7,d
    jp NZ,asm_mc68882_nan
    ld c,__FPU_OP_FMOVE|__FPU_TO_FP1
    call asm_mc68882_fload      ; FP1 = x
    jp C,asm_mc68882_nan
    ld hl,acosh_commands
    jp asm_mc68882_finish

    SECTION rodata_fp_mc68882

.acosh_commands
    defw __FPU_FP1_FP0|__FPU_OP_FMOVE
    defw __FPU_FP0_FP0|__FPU_OP_FMUL
    defw __FPU_ROM_FP2|__FPU_ROM_ONE
    defw __FPU_FP2_FP0|__FPU_OP_FSUB
    defw __FPU_FP0_FP0|__FPU_OP_FSQRT
    defw __FPU_FP1_FP0|__FPU_OP_FADD
    defw __FPU_FP0_FP0|__FPU_OP_FLOGN
    defw 0
