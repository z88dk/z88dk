;
; asm_mc68882_ldexp - multiply by a power of 2
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_ldexp

    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_fstore
    EXTERN  asm_mc68882_nan

    ; An ordinary number only needs its exponent changed. Zero, infinity, NaN,
    ; and anything that starts or ends outside the range of normal floats go
    ; to the FPU.
    ;
    ; enter : dehl = IEEE float
    ;         a = power, -126 to 127
    ;
    ; exit  : dehl = float * 2^power
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_ldexp
    ld b,a
    ld a,e
    rla
    ld a,d
    rla                         ; a = exponent
    or a
    jr Z,slow
    cp 0xFF
    jr Z,slow

    add a,b
    ld c,a                      ; c = new exponent
    sbc a,a
    xor b
    jp M,slow                   ; it went past either end
    ld a,c
    or a
    jr Z,slow
    inc a
    jr Z,slow

    ld a,d
    rla                         ; carry = sign
    ld a,c
    rra
    ld d,a                      ; carry = low bit of the exponent
    rl e
    rrc e                       ; which goes to the top of e
    ret

.slow
    push bc
    ld c,__FPU_OP_FMOVE
    call asm_mc68882_fload
    pop bc
    jp C,asm_mc68882_nan

    ld a,b
    add a,127
    srl a
    ld d,a
    ld e,0
    rr e
    ld hl,0                     ; dehl = 2^power
    ld c,__FPU_OP_FMUL
    call asm_mc68882_fload
    jp C,asm_mc68882_nan
    jp asm_mc68882_fstore
