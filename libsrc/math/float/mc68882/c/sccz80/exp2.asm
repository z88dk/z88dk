;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  exp2
    EXTERN  asm_mc68882_exp2

    ; stack = float, ret. The caller takes the float off.

.exp2
    pop bc
    pop hl
    pop de
    push de
    push hl
    push bc
    jp asm_mc68882_exp2
