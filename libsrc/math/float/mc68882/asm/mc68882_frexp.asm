;
; asm_mc68882_frexp - split into a fraction and a power of 2
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_mc68882_frexp

    EXTERN  asm_mc68882_fpclassify
    EXTERN  asm_mc68882_ldexp

    ; enter : dehl = IEEE float x
    ;         bc = int *
    ;
    ; exit  : dehl = fraction, 0.5 or more and less than 1
    ;         *bc = power
    ;         zero, infinity and NaN come back as they are, with a power of 0
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_frexp
    call asm_mc68882_fpclassify
    or a
    jr Z,normal
    cp 4
    jr Z,subnormal

    xor a
    ld (bc),a
    inc bc
    ld (bc),a
    ret

.subnormal
    push bc
    ld a,24
    call asm_mc68882_ldexp      ; make it a normal one first
    pop bc
    call exponent
    sub 126+24
    jr store

.normal
    call exponent
    sub 126

.store
    ld (bc),a
    inc bc
    sbc a,a
    ld (bc),a
    ld a,d
    and 0x80
    or 0x3F
    ld d,a
    res 7,e                     ; the exponent of 0.5
    ret

.exponent
    ld a,e
    rla
    ld a,d
    rla
    ret
