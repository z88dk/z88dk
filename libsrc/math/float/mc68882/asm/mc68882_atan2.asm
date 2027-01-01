;
; asm_mc68882_atan2_callee - the angle of the point (x,y)
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_atan2_callee

    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_finish
    EXTERN  asm_mc68882_fpclassify
    EXTERN  asm_mc68882_nan

    ; enter : stack = IEEE float y, ret
    ;         dehl = IEEE float x
    ;
    ; exit  : dehl = angle, -pi to pi
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.asm_mc68882_atan2_callee
    exx
    pop bc
    pop hl
    pop de                      ; dehl = y
    push bc

    call asm_mc68882_fpclassify
    exx                         ; dehl = x
    ld b,a
    call asm_mc68882_fpclassify
    cp b
    jr NZ,divide
    rrca
    jr NC,divide

    ; Both are zero or both are infinite, and y / x would be a NaN. Only the
    ; signs matter, so put 1 in place of x, and of y if that is infinite.
    call one
    bit 1,b
    jr Z,divide
    exx
    call one
    exx

.divide
    exx                         ; dehl = y
    ld c,__FPU_OP_FMOVE
    call asm_mc68882_fload      ; FP0 = y
    exx                         ; dehl = x
    jp C,asm_mc68882_nan
    ld c,__FPU_OP_FDIV
    call asm_mc68882_fload      ; FP0 = y / x
    jp C,asm_mc68882_nan

    ld hl,atan_commands
    bit 7,d
    jr Z,finish                 ; x is positive

    ld hl,atan_plus_pi_commands
    exx
    bit 7,d
    exx
    jr Z,finish
    ld hl,atan_minus_pi_commands

.finish
    jp asm_mc68882_finish

.one
    ld a,d
    and 0x80
    or 0x3F
    ld d,a
    ld e,0x80
    ld hl,0
    ret

    SECTION rodata_fp_mc68882

.atan_commands
    defw __FPU_FP0_FP0|__FPU_OP_FATAN
    defw 0

.atan_plus_pi_commands
    defw __FPU_FP0_FP0|__FPU_OP_FATAN
    defw __FPU_ROM_FP1|__FPU_ROM_PI
    defw __FPU_FP1_FP0|__FPU_OP_FADD
    defw 0

.atan_minus_pi_commands
    defw __FPU_FP0_FP0|__FPU_OP_FATAN
    defw __FPU_ROM_FP1|__FPU_ROM_PI
    defw __FPU_FP1_FP0|__FPU_OP_FSUB
    defw 0
