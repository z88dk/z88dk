;
; asm_mc68882_select_callee - the part fmin and fmax share
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_select_callee

    EXTERN  asm_mc68882_compare_callee
    EXTERN  asm_mc68882_fpclassify

    ; enter : stack = IEEE float left, ret
    ;         dehl = IEEE float right
    ;         a = the __FPU_CMP_ results that pick left
    ;
    ; exit  : dehl = left or right
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.asm_mc68882_select_callee
    exx
    pop bc
    pop hl
    pop de
    push de
    push hl                     ; left
    exx
    push de
    push hl                     ; right
    push af
    exx
    push bc                     ; stack = left, right, a, ret
    push de
    push hl
    exx
    call compare                ; a = result
    pop hl                      ; ret
    pop bc                      ; b = results that pick left
    ld c,a
    and b
    ld a,c
    exx
    pop hl
    pop de                      ; dehl = right
    jr NZ,left
    cp __FPU_CMP_UN
    jr NZ,right
    call asm_mc68882_fpclassify
    cp 2
    jr Z,left                   ; right is the NaN

.right
    pop bc
    pop bc
    jr done

.left
    pop hl
    pop de

.done
    exx
    push hl
    exx
    ret

.compare
    call asm_mc68882_compare_callee
    ret
