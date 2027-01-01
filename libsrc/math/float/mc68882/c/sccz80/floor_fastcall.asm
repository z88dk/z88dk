;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  floor_fastcall
    EXTERN  asm_mc68882_floor

    defc    floor_fastcall = asm_mc68882_floor
