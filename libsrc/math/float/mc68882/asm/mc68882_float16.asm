;
; asm_mc68882_float16, asm_mc68882_float16u - int to IEEE float
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_mc68882_float16
    PUBLIC  asm_mc68882_float16u

    EXTERN  asm_mc68882_float32

    ; enter : hl = int, signed for float16 and unsigned for float16u
    ;
    ; exit  : dehl = IEEE float
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_float16
    ld a,h
    rlca
    sbc a,a
    ld d,a
    ld e,a
    jp asm_mc68882_float32

.asm_mc68882_float16u
    ld de,0
    jp asm_mc68882_float32
