;
; asm_mc68882_float32, asm_mc68882_float32u - long to IEEE float
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_float32
    PUBLIC  asm_mc68882_float32u

    EXTERN  asm_mc68882_lload
    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_fstore
    EXTERN  asm_mc68882_nan

    ; enter : dehl = long, signed for float32 and unsigned for float32u
    ;
    ; exit  : dehl = IEEE float
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_float32u
    bit 7,d
    jr Z,asm_mc68882_float32

    call asm_mc68882_lload      ; the FPU takes it as negative
    jp C,asm_mc68882_nan
    ld de,0x4F80                ; so add 2^32
    ld hl,0
    ld c,__FPU_OP_FADD
    call asm_mc68882_fload
    jr finish

.asm_mc68882_float32
    call asm_mc68882_lload

.finish
    jp C,asm_mc68882_nan
    jp asm_mc68882_fstore
