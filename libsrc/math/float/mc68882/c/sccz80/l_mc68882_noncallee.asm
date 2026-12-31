;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_fp_mc68882

    PUBLIC  l_mc68882_noncallee

    ; Call a callee function and leave the caller's arguments on the stack
    ;
    ; enter : stack = left, right, ret
    ;         bc = function, which takes stack = left, ret and dehl = right

.l_mc68882_noncallee
    pop af
    pop hl
    pop de                      ; dehl = right
    exx
    pop hl
    pop de                      ; dehl = left
    push de
    push hl
    exx
    push de
    push hl
    push af
    exx
    push de
    push hl
    exx
    call function
    ret

.function
    push bc
    ret
