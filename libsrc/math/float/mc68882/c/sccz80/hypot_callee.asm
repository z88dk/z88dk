;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  hypot_callee
    EXTERN  asm_mc68882_hypot_callee

    ; stack = left, right, ret

.hypot_callee
    pop bc
    pop hl
    pop de                      ; dehl = right
    push bc
    jp asm_mc68882_hypot_callee
