;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  poly_callee
    EXTERN  asm_mc68882_poly

    ; stack = float x, float d[], unsigned int n, ret

.poly_callee
    pop af
    pop de                      ; n
    pop hl                      ; d
    exx
    pop hl
    pop de                      ; x
    exx
    push af
    jp asm_mc68882_poly
