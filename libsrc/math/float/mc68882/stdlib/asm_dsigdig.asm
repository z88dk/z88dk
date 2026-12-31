;
; asm_dsigdig - how many digits strtod should read
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_dsigdig

    ; exit  : b = hexadecimal digits
    ;         c = decimal digits
    ;
    ; uses  : bc

.asm_dsigdig
    ld bc,0x0608
    ret
