;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  fmod
    EXTERN  asm_mc68882_fmod_callee
    EXTERN  l_mc68882_noncallee

    ; stack = left, right, ret. The caller takes them off.

.fmod
    ld bc,asm_mc68882_fmod_callee
    jp l_mc68882_noncallee
