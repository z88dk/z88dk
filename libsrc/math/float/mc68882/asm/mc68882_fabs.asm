;
; asm_mc68882_fabs - absolute value
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_mc68882_fabs

    ; enter : dehl = IEEE float
    ;
    ; exit  : dehl = |float|
    ;
    ; uses  : d

.asm_mc68882_fabs
    res 7,d
    ret
