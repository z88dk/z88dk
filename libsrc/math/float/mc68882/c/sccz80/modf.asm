;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  modf
    EXTERN  asm_mc68882_modf

    ; stack = float, float *, ret. The caller takes them off.

.modf
    pop af
    pop bc                      ; float *
    pop hl
    pop de                      ; dehl = float
    push de
    push hl
    push bc
    push af
    jp asm_mc68882_modf
