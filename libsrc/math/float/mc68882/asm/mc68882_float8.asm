;
; asm_mc68882_float8, asm_mc68882_float8u - char to IEEE float
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_mc68882_float8
    PUBLIC  asm_mc68882_float8u

    EXTERN  asm_mc68882_float32

    ; enter : l = char, signed for float8 and unsigned for float8u
    ;
    ; exit  : dehl = IEEE float
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_float8
    ld a,l
    rlca
    sbc a,a
    ld h,a
    ld d,a
    ld e,a
    jp asm_mc68882_float32

.asm_mc68882_float8u
    ld h,0
    ld de,0
    jp asm_mc68882_float32
