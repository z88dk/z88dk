;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  l_mc68882_dtoa

    ; enter : stack = float, int precision, char *, ret
    ;         bc = asm_dtoa, asm_dtoe or asm_dtog

.l_mc68882_dtoa
    pop af
    pop hl                      ; char *
    pop de                      ; precision
    exx
    pop hl
    pop de                      ; dehl' = float
    push de
    push hl
    exx
    push de
    push hl
    push af
    push bc
    ld c,0                      ; no flags
    ret
