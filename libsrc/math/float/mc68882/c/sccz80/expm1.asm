;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  expm1
    EXTERN  asm_mc68882_expm1

    ; stack = float, ret. The caller takes the float off.

.expm1
    pop bc
    pop hl
    pop de
    push de
    push hl
    push bc
    jp asm_mc68882_expm1
