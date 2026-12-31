;
; asm_mc68882_acos - arc cosine
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_acos

    EXTERN  asm_mc68882_unary

    ; enter : dehl = IEEE float
    ;
    ; exit  : dehl = arc cosine
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_acos
    ld c,__FPU_OP_FACOS
    jp asm_mc68882_unary
