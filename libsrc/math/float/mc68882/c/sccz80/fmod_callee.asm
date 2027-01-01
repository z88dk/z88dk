;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  fmod_callee
    EXTERN  asm_mc68882_fmod_callee

    ; stack = left, right, ret

.fmod_callee
    pop bc
    pop hl
    pop de                      ; dehl = right
    push bc
    jp asm_mc68882_fmod_callee
