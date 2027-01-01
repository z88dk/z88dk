;
; asm_mc68882_hypot_callee - square root of left^2 + right^2
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_hypot_callee

    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_finish
    EXTERN  asm_mc68882_nan

    ; The squares cannot overflow, the FPU has 15 bits of exponent for them.
    ;
    ; enter : stack = IEEE float left, ret
    ;         dehl = IEEE float right
    ;
    ; exit  : dehl = hypotenuse
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.asm_mc68882_hypot_callee
    exx
    pop bc
    pop hl
    pop de                      ; dehl = left
    push bc

    ld c,__FPU_OP_FMOVE
    call asm_mc68882_fload      ; FP0 = left
    exx                         ; dehl = right
    jp C,asm_mc68882_nan
    ld c,__FPU_OP_FMOVE|__FPU_TO_FP1
    call asm_mc68882_fload      ; FP1 = right
    jp C,asm_mc68882_nan

    ld hl,hypot_commands
    jp asm_mc68882_finish

    SECTION rodata_fp_mc68882

.hypot_commands
    defw __FPU_FP0_FP0|__FPU_OP_FMUL
    defw __FPU_FP1_FP1|__FPU_OP_FMUL
    defw __FPU_FP1_FP0|__FPU_OP_FADD
    defw __FPU_FP0_FP0|__FPU_OP_FSQRT
    defw 0
