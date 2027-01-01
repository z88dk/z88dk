;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  atan
    EXTERN  asm_mc68882_atan

    ; stack = float, ret. The caller takes the float off.

.atan
    pop bc
    pop hl
    pop de
    push de
    push hl
    push bc
    jp asm_mc68882_atan
