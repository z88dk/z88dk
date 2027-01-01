;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  ldexp
    EXTERN  asm_mc68882_scalbn

    ; stack = float, int, ret. The caller takes them off.

.ldexp
    pop af
    pop bc                      ; int
    pop hl
    pop de                      ; dehl = float
    push de
    push hl
    push bc
    push af
    jp asm_mc68882_scalbn
