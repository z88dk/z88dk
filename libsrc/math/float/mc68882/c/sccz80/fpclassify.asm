;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  fpclassify
    EXTERN  asm_mc68882_fpclassify

    ; stack = float, ret. The caller takes the float off.

.fpclassify
    pop bc
    pop hl
    pop de
    push de
    push hl
    push bc
    call asm_mc68882_fpclassify
    ld l,a
    ld h,0
    ret
