;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  l_f32_swap

    ; enter : stack = left, ret
    ;         dehl = right
    ;
    ; exit  : stack = right, ret
    ;         dehl = left

.l_f32_swap
    pop bc
    ex (sp),hl                  ; hl = left low word
    exx
    pop hl                      ; right low word
    exx
    ex de,hl                    ; hl = right high word, de = left low word
    ex (sp),hl                  ; hl = left high word
    exx
    push hl
    exx
    ex de,hl
    push bc
    ret
