;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  mul10u
    EXTERN  asm_mc68882_mul10

    ; stack = float, ret. The caller takes the float off.

.mul10u
    pop bc
    pop hl
    pop de
    push de
    push hl
    push bc
    jp asm_mc68882_mul10
