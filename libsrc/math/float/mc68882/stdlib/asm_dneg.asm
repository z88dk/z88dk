;
; asm_dneg - change the sign for strtod
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_dneg

    EXTERN  asm_mc68882_neg

    ; enter : dehl' = IEEE float x
    ;
    ; exit  : dehl' = -x
    ;
    ; uses  : af, d'

.asm_dneg
    exx
    call asm_mc68882_neg
    exx
    ret
