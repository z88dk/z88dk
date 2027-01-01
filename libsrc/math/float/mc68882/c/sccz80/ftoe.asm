;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  ftoe
    EXTERN  asm_dtoe
    EXTERN  l_mc68882_dtoa

    ; stack = float, int precision, char *, ret. The caller takes them off.

.ftoe
    ld bc,asm_dtoe
    jp l_mc68882_dtoa
