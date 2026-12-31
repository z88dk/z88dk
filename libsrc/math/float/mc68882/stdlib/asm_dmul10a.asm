;
; asm_dmul10a - multiply by 10 for strtod
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_dmul10a

    EXTERN  asm_mc68882_mul10

    ; enter : dehl' = IEEE float x
    ;
    ; exit  : dehl' = x * 10
    ;
    ; uses  : af, bc', de', hl'

.asm_dmul10a
    exx
    call asm_mc68882_mul10
    exx
    or a
    ret
