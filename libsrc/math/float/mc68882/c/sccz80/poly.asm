;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  poly
    EXTERN  asm_mc68882_poly

    ; stack = float x, float d[], unsigned int n, ret. The caller takes them off.

.poly
    pop af
    pop de                      ; n
    pop hl                      ; d
    exx
    pop hl
    pop de                      ; x
    push de
    push hl
    exx
    push hl
    push de
    push af
    jp asm_mc68882_poly
