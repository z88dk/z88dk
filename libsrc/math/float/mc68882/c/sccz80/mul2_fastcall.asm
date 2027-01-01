;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  mul2_fastcall
    EXTERN  asm_mc68882_ldexp

.mul2_fastcall
    ld a,1
    jp asm_mc68882_ldexp
