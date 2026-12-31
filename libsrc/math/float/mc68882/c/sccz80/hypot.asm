;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  hypot
    EXTERN  asm_mc68882_hypot_callee
    EXTERN  l_mc68882_noncallee

    ; stack = left, right, ret. The caller takes them off.

.hypot
    ld bc,asm_mc68882_hypot_callee
    jp l_mc68882_noncallee
