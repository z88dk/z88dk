;
; asm_dadd - add for strtod
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_dadd

    EXTERN  asm_mc68882_fadd_callee

    ; enter : dehl' = IEEE float x
    ;         dehl = IEEE float y
    ;
    ; exit  : dehl' = x + y
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.asm_dadd
    push de
    push hl
    exx
    call asm_mc68882_fadd_callee
    exx
    or a
    ret
