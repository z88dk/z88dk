;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  invsqrt
    EXTERN  asm_mc68882_invsqrt

    ; stack = float, ret. The caller takes the float off.

.invsqrt
    pop bc
    pop hl
    pop de
    push de
    push hl
    push bc
    jp asm_mc68882_invsqrt
