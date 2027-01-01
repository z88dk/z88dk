;
; asm_mc68882_modf - split into an integer and a fraction
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_mc68882_modf

    EXTERN  asm_mc68882_trunc
    EXTERN  asm_mc68882_fsub_callee
    EXTERN  asm_mc68882_fpclassify

    ; enter : dehl = IEEE float x
    ;         bc = float *
    ;
    ; exit  : dehl = fraction
    ;         *bc = integer
    ;         both have the sign of x
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.asm_mc68882_modf
    push bc
    push de
    push hl
    call asm_mc68882_trunc      ; dehl = integer, carry set if there is more
    exx
    pop hl
    pop de                      ; dehl' = x
    pop bc
    exx

    ld a,l                      ; nothing here changes the carry
    exx
    ld (bc),a
    inc bc
    exx
    ld a,h
    exx
    ld (bc),a
    inc bc
    exx
    ld a,e
    exx
    ld (bc),a
    inc bc
    exx
    ld a,d
    exx
    ld (bc),a                   ; dehl = x, dehl' = integer
    jr NC,whole

    push de
    push hl
    exx
    call asm_mc68882_fsub_callee
    ret

.whole
    call asm_mc68882_fpclassify
    cp 2
    ret Z                       ; NaN
    ld a,d
    and 0x80
    ld d,a
    ld e,0
    ld h,e
    ld l,e
    ret
