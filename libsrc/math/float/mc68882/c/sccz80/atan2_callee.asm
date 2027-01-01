;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  atan2_callee
    EXTERN  asm_mc68882_atan2_callee

    ; stack = left, right, ret

.atan2_callee
    pop bc
    pop hl
    pop de                      ; dehl = right
    push bc
    jp asm_mc68882_atan2_callee
