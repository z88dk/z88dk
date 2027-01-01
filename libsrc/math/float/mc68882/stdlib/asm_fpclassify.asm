;
; asm_fpclassify - what kind of number it is, for dtoa
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_fpclassify

    EXTERN  asm_mc68882_fpclassify

    ; enter : dehl' = IEEE float
    ;
    ; exit  : a = 0 a number, 1 zero, 2 NaN, 3 infinite
    ;
    ; uses  : af

.asm_fpclassify
    exx
    call asm_mc68882_fpclassify
    exx
    cp 4
    ret NZ
    xor a                       ; subnormals print like any other
    ret
