;
; asm_dconst_1 - the constant 1 for strtod
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_dconst_1

    ; exit  : dehl = 1
    ;
    ; uses  : de, hl

.asm_dconst_1
    ld de,0x3F80
    ld hl,0
    ret
