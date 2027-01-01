;
; asm_mc68882_poly - evaluate a polynomial
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_poly

    EXTERN  asm_mc68882_commands
    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_fstore
    EXTERN  asm_mc68882_nan

    ; Horner's rule. Only the coefficients are sent, the sum stays in the FPU.
    ;
    ; enter : dehl' = IEEE float x
    ;         hl = float d[]
    ;         de = n, the index of the last coefficient
    ;
    ; exit  : dehl = d[0] + d[1]*x + d[2]*x^2 ... + d[n]*x^n
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.asm_mc68882_poly
    ld b,d
    ld c,e
    inc bc                      ; bc = coefficients
    add hl,de
    add hl,de
    add hl,de
    add hl,de
    inc hl
    inc hl
    inc hl                      ; hl = last byte of the last one

    exx
    ld c,__FPU_OP_FMOVE|__FPU_TO_FP1
    call asm_mc68882_fload      ; FP1 = x
    jp C,asm_mc68882_nan
    call coefficient
    ld c,__FPU_OP_FMOVE
    jr first

.next
    exx
    ld hl,poly_commands
    call asm_mc68882_commands   ; FP0 = FP0 * x
    jp C,asm_mc68882_nan
    call coefficient
    ld c,__FPU_OP_FADD

.first
    call asm_mc68882_fload      ; FP0 = FP0 + coefficient
    jp C,asm_mc68882_nan
    exx
    dec bc
    ld a,b
    or c
    jr NZ,next
    jp asm_mc68882_fstore

    ; enter : hl' = last byte of a float
    ;
    ; exit  : dehl = the float
    ;         hl' = last byte of the one before it
    ;
    ; uses  : af, de, hl, hl'

.coefficient
    exx
    ld a,(hl)
    dec hl
    exx
    ld d,a
    exx
    ld a,(hl)
    dec hl
    exx
    ld e,a
    exx
    ld a,(hl)
    dec hl
    exx
    ld h,a
    exx
    ld a,(hl)
    dec hl
    exx
    ld l,a
    ret

    SECTION rodata_fp_mc68882

.poly_commands
    defw __FPU_FP1_FP0|__FPU_OP_FMUL
    defw 0
