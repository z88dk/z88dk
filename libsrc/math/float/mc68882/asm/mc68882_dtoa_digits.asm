;
; __dtoa_digits - write decimal digits
;
; Copyright (c) 2020 Phillip Stevens
; Adapted from am9511/asm/z80/am32__dtoa_digits.asm for the MC68882, 2026 John Scherer
;
; This Source Code Form is subject to the terms of the Mozilla Public
; License, v. 2.0. If a copy of the MPL was not distributed with this
; file, You can obtain one at http://mozilla.org/MPL/2.0/.
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  __dtoa_digits

    ; enter : dehl' = the next digit in the top four bits, then the fraction
    ;         b = digits to write
    ;         c = significant digits left
    ;         hl = char *
    ;
    ; exit  : b, c, hl = brought up to date
    ;         carry clear if the significant digits ran out first
    ;
    ; uses  : af, bc, hl, bc', de', hl'

.__dtoa_digits
    ld a,c
    or a
    ret Z

    exx
    ld a,d
    rrca
    rrca
    rrca
    rrca
    and 0x0F
    add a,'0'
    exx
    ld (hl),a
    inc hl

    exx
    ld a,d
    and 0x0F
    ld d,a
    push de
    ld b,h
    ld c,l                      ; stack, bc = fraction
    add hl,hl
    rl e
    rl d
    add hl,hl
    rl e
    rl d                        ; * 4
    add hl,bc
    ex (sp),hl
    ex de,hl
    adc hl,de
    ex de,hl
    pop hl                      ; * 5
    add hl,hl
    rl e
    rl d                        ; * 10
    exx

    dec c
    djnz __dtoa_digits
    scf
    ret
