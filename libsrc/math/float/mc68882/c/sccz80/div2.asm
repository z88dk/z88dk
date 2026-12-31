;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  div2
    EXTERN  div2_fastcall

    ; stack = float, ret. The caller takes the float off.

.div2
    pop bc
    pop hl
    pop de
    push de
    push hl
    push bc
    jp div2_fastcall
