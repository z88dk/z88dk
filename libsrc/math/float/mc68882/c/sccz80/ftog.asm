;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  ftog
    EXTERN  asm_dtog
    EXTERN  l_mc68882_dtoa

    ; stack = float, int precision, char *, ret. The caller takes them off.

.ftog
    ld bc,asm_dtog
    jp l_mc68882_dtoa
