;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  fmin_callee
    EXTERN  asm_mc68882_fmin_callee

    ; stack = left, right, ret

.fmin_callee
    pop bc
    pop hl
    pop de                      ; dehl = right
    push bc
    jp asm_mc68882_fmin_callee
