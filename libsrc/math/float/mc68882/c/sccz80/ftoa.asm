;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  ftoa
    EXTERN  asm_dtoa
    EXTERN  l_mc68882_dtoa

    ; stack = float, int precision, char *, ret. The caller takes them off.

.ftoa
    ld bc,asm_dtoa
    jp l_mc68882_dtoa
