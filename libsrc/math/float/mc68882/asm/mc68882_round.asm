;
; asm_mc68882_round - nearest integer, halves go away from zero
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_round

    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_finish
    EXTERN  asm_mc68882_nan

    ; enter : dehl = IEEE float x
    ;
    ; exit  : dehl = round(x)
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_round
    ld a,d
    and 0x7F
    cp 0x4B
    ret NC                      ; 2^23 or more has no fraction

    ld c,__FPU_OP_FMOVE
    call asm_mc68882_fload
    jp C,asm_mc68882_nan
    ld a,d
    and 0x80
    or 0x3F
    ld d,a
    ld e,0
    ld h,e
    ld l,e                      ; a half with the sign of x
    ld c,__FPU_OP_FADD
    call asm_mc68882_fload      ; the FPU has the bits to do this exactly
    jp C,asm_mc68882_nan
    ld hl,round_commands
    jp asm_mc68882_finish

    SECTION rodata_fp_mc68882

.round_commands
    defw __FPU_FP0_FP0|__FPU_OP_FINTRZ
    defw 0
