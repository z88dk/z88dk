;
; asm_mc68882_unary - the part all one instruction functions share
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_mc68882_unary

    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_fstore
    EXTERN  asm_mc68882_nan

    ; enter : dehl = IEEE float x
    ;         c = __FPU_OP_
    ;
    ; exit  : dehl = <op> x
    ;
    ; uses  : af, bc, de, hl

.asm_mc68882_unary
    call asm_mc68882_fload      ; FP0 = <op> x
    jp C,asm_mc68882_nan
    jp asm_mc68882_fstore
