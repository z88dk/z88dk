;
; asm_mc68882_asinh - inverse hyperbolic sine
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_asinh

    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_finish
    EXTERN  asm_mc68882_nan

    ; This is log(|x| + sqrt(x^2 + 1)) with the sign of x. Below 2^-13 x is
    ; already the nearest float, and the sum would lose most of its bits.
    ;
    ; enter : dehl = IEEE float x
    ;
    ; exit  : dehl = asinh(x)
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_asinh
    ld a,d
    and 0x7F
    cp 0x39
    ret C

    push de
    ld d,a
    ld c,__FPU_OP_FMOVE|__FPU_TO_FP1
    call asm_mc68882_fload      ; FP1 = |x|
    pop bc                      ; b = sign
    jp C,asm_mc68882_nan
    push bc
    ld hl,asinh_commands
    call asm_mc68882_finish
    pop af
    and 0x80
    or d
    ld d,a
    ret

    SECTION rodata_fp_mc68882

.asinh_commands
    defw __FPU_FP1_FP0|__FPU_OP_FMOVE
    defw __FPU_FP0_FP0|__FPU_OP_FMUL
    defw __FPU_ROM_FP2|__FPU_ROM_ONE
    defw __FPU_FP2_FP0|__FPU_OP_FADD
    defw __FPU_FP0_FP0|__FPU_OP_FSQRT
    defw __FPU_FP1_FP0|__FPU_OP_FADD
    defw __FPU_FP0_FP0|__FPU_OP_FLOGN
    defw 0
