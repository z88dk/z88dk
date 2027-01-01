;
; asm_mc68882_binary_callee - the part all two operand arithmetic shares
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_binary_callee

    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_fstore
    EXTERN  asm_mc68882_nan

    ; The FPU works to 64 bits and rounds once more to 24 on the way out. That
    ; is enough spare for the sum, difference, product and quotient of two
    ; floats to come out as if they had been rounded once.
    ;
    ; enter : stack = IEEE float left, ret
    ;         dehl = IEEE float right
    ;         a = __FPU_OP_
    ;
    ; exit  : dehl = left <op> right
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.asm_mc68882_binary_callee
    exx                         ; keep right
    pop bc
    pop hl
    pop de                      ; dehl = left
    push bc

    push af
    ld c,__FPU_OP_FMOVE
    call asm_mc68882_fload      ; FP0 = left
    exx                         ; dehl = right
    pop bc                      ; b = operation, carry is kept
    jp C,asm_mc68882_nan

    ld c,b
    call asm_mc68882_fload      ; FP0 = left <op> right
    jp C,asm_mc68882_nan

    jp asm_mc68882_fstore
