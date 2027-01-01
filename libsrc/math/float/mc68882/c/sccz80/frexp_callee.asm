;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  frexp_callee
    EXTERN  asm_mc68882_frexp

    ; stack = float, int *, ret

.frexp_callee
    pop af
    pop bc                      ; int *
    pop hl
    pop de                      ; dehl = float
    push af
    jp asm_mc68882_frexp
