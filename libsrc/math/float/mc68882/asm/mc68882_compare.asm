;
; asm_mc68882_compare_callee - compare two IEEE floats
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_compare_callee

    ; This does not use the FPU. Sending it two operands takes many times
    ; longer than comparing them here.
    ;
    ; enter : stack = IEEE float left, ret1, ret0
    ;         dehl = IEEE float right
    ;
    ; exit  : a = one of __FPU_CMP_EQ, __FPU_CMP_LT (left < right),
    ;             __FPU_CMP_GT, __FPU_CMP_UN
    ;         stack = ret1
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.asm_mc68882_compare_callee
    exx                         ; keep right
    pop bc
    pop af
    pop hl
    pop de                      ; dehl = left
    push af
    push bc

    call key
    jr C,unordered
    exx
    call key
    jr C,unordered

    ; dehl = key of right, dehl' = key of left
    ld a,d
    exx
    cp d
    exx
    jr NZ,different
    ld a,e
    exx
    cp e
    exx
    jr NZ,different
    ld a,h
    exx
    cp h
    exx
    jr NZ,different
    ld a,l
    exx
    cp l
    exx
    jr NZ,different

    ld a,__FPU_CMP_EQ
    ret

.different
    ld a,__FPU_CMP_LT
    ret NC                      ; right is the larger
    ld a,__FPU_CMP_GT
    ret

.unordered
    ld a,__FPU_CMP_UN
    ret

    ; Turn a float into a number that sorts the same way when it is read as
    ; an unsigned long. Both zeros give the same one.
    ;
    ; enter : dehl = IEEE float
    ;
    ; exit  : dehl = key
    ;         carry set if it is a NaN
    ;
    ; uses  : af, b, de, hl

.key
    ld a,d
    and 0x7F
    ld b,a
    or e
    or h
    or l
    jr Z,positive               ; e, h and l are zero, d becomes 0x80

    ld a,b
    cp 0x7F
    jr NZ,number
    ld a,e
    cp 0x80
    jr C,number
    and 0x7F
    or h
    or l
    scf
    ret NZ                      ; NaN

.number
    bit 7,d
    jr Z,positive
    ld a,d
    cpl
    ld d,a
    ld a,e
    cpl
    ld e,a
    ld a,h
    cpl
    ld h,a
    ld a,l
    cpl
    ld l,a
    or a
    ret

.positive
    set 7,d
    or a
    ret
