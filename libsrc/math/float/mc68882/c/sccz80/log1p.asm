;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  log1p
    EXTERN  asm_mc68882_log1p

    ; stack = float, ret. The caller takes the float off.

.log1p
    pop bc
    pop hl
    pop de
    push de
    push hl
    push bc
    jp asm_mc68882_log1p
