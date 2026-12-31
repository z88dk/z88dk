;
; asm_mc68882_trunc - drop the fraction
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_mc68882_trunc

    ; This does not use the FPU.
    ;
    ; enter : dehl = IEEE float x
    ;
    ; exit  : dehl = x without its fraction
    ;         carry set if there was one
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_trunc
    ld a,e
    rla
    ld a,d
    rla                         ; a = exponent
    sub 127
    jr NC,not_small

    ld a,d                      ; less than 1, only the sign stays
    and 0x7F
    or e
    or h
    or l
    ld b,a
    ld a,d
    and 0x80
    ld d,a
    ld e,0
    ld h,e
    ld l,e
    jr dropped

.not_small
    cp 23
    ret NC                      ; no room for a fraction, or not a number
    cp 7
    jr NC,not_e

    cpl
    add a,8                     ; 1 to 7 bits of e
    call mask
    cpl
    and e
    or h
    or l
    ld b,a
    ld a,e
    and c
    ld e,a
    ld hl,0
    jr dropped

.not_e
    cp 15
    jr NC,not_h

    cpl
    add a,16                    ; 1 to 8 bits of h
    call mask
    cpl
    and h
    or l
    ld b,a
    ld a,h
    and c
    ld h,a
    ld l,0
    jr dropped

.not_h
    cpl
    add a,24                    ; 1 to 8 bits of l
    call mask
    cpl
    and l
    ld b,a
    ld a,l
    and c
    ld l,a

.dropped
    xor a
    cp b                        ; b = the bits that went
    ret

    ; enter : a = 1 to 8
    ;
    ; exit  : a, c = 0xFF with that many low bits clear
    ;
    ; uses  : f, b

.mask
    ld b,a
    ld a,0xFF
.shift
    add a,a
    djnz shift
    ld c,a
    ret
