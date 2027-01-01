;
; asm_mc68882_floor - the largest integer not above x
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_mc68882_floor

    EXTERN  asm_mc68882_trunc
    EXTERN  asm_mc68882_fadd_callee

    ; enter : dehl = IEEE float x
    ;
    ; exit  : dehl = floor(x)
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.asm_mc68882_floor
    call asm_mc68882_trunc
    ret NC                      ; it is an integer
    bit 7,d
    ret Z

    push de
    push hl
    ld de,0xBF80
    ld hl,0
    call asm_mc68882_fadd_callee
    ret
