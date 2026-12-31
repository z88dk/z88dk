;
; asm_mc68882_scalbn - multiply by any power of 2
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_scalbn

    EXTERN  asm_mc68882_ldexp
    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_lop
    EXTERN  asm_mc68882_fstore
    EXTERN  asm_mc68882_nan

    ; enter : dehl = IEEE float x
    ;         bc = signed power
    ;
    ; exit  : dehl = x * 2^power
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_scalbn
    ld a,b
    or a
    ld a,c
    jr Z,above
    inc b
    jr NZ,below
    cp 0x82                     ; -126
    jr C,below
    jp asm_mc68882_ldexp

.above
    cp 0x80
    jp C,asm_mc68882_ldexp

    jr far

.below
    dec b
.far
    push bc
    ld c,__FPU_OP_FMOVE
    call asm_mc68882_fload
    pop hl
    jp C,asm_mc68882_nan
    ld a,h
    rlca
    sbc a,a
    ld d,a
    ld e,a
    ld c,__FPU_OP_FSCALE
    call asm_mc68882_lop
    jp C,asm_mc68882_nan
    jp asm_mc68882_fstore
