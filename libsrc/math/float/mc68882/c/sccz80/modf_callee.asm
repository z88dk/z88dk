;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  modf_callee
    EXTERN  asm_mc68882_modf

    ; stack = float, float *, ret

.modf_callee
    pop af
    pop bc                      ; float *
    pop hl
    pop de                      ; dehl = float
    push af
    jp asm_mc68882_modf
