;
; asm_mc68882_fpclassify - what kind of number it is
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_mc68882_fpclassify

    ; enter : dehl = IEEE float
    ;
    ; exit  : a = 0 normal, 1 zero, 2 NaN, 3 infinite, 4 subnormal
    ;
    ; uses  : af

.asm_mc68882_fpclassify
    ld a,e
    rla
    ld a,d
    rla                         ; a = exponent
    or a
    jr Z,small
    inc a
    jr Z,large
    xor a
    ret

.small
    call fraction
    ld a,1
    ret Z
    ld a,4
    ret

.large
    call fraction
    ld a,3
    ret Z
    dec a
    ret

.fraction
    ld a,e
    and 0x7F
    or h
    or l
    ret
