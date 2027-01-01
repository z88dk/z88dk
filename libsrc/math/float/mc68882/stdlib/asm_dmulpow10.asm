;
; asm_dmulpow10 - multiply by a power of 10 for strtod
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_dmulpow10

    EXTERN  asm_mc68882_lop
    EXTERN  asm_mc68882_unary

    ; enter : dehl' = IEEE float x
    ;         a = signed power
    ;
    ; exit  : dehl' = x * 10^a
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.asm_dmulpow10
    ld l,a
    rlca
    sbc a,a
    ld h,a
    ld d,a
    ld e,a
    ld c,__FPU_OP_FTENTOX
    call asm_mc68882_lop        ; FP0 = 10^a
    exx
    ld c,__FPU_OP_FMUL
    call asm_mc68882_unary
    exx
    or a
    ret
