;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  log2_fastcall
    EXTERN  asm_mc68882_log2

    defc    log2_fastcall = asm_mc68882_log2
