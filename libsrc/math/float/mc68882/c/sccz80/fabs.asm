;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  fabs
    EXTERN  asm_mc68882_fabs

    ; stack = float, ret. The caller takes the float off.

.fabs
    pop bc
    pop hl
    pop de
    push de
    push hl
    push bc
    jp asm_mc68882_fabs
