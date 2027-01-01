;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  frexp
    EXTERN  asm_mc68882_frexp

    ; stack = float, int *, ret. The caller takes them off.

.frexp
    pop af
    pop bc                      ; int *
    pop hl
    pop de                      ; dehl = float
    push de
    push hl
    push bc
    push af
    jp asm_mc68882_frexp
