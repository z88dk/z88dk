;
; asm_mc68882_nan - the answer when the FPU did not give one
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    PUBLIC  asm_mc68882_nan

    ; exit  : dehl = NaN
    ;
    ; uses  : de, hl

.asm_mc68882_nan
    ld de,0x7FFF
    ld hl,0xFFFF
    ret
