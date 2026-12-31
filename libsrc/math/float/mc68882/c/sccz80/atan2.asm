;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  atan2
    EXTERN  asm_mc68882_atan2_callee
    EXTERN  l_mc68882_noncallee

    ; stack = left, right, ret. The caller takes them off.

.atan2
    ld bc,asm_mc68882_atan2_callee
    jp l_mc68882_noncallee
