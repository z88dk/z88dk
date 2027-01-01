;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  mul2
    EXTERN  mul2_fastcall

    ; stack = float, ret. The caller takes the float off.

.mul2
    pop bc
    pop hl
    pop de
    push de
    push hl
    push bc
    jp mul2_fastcall
