;
; __dtoa_base10 - split a float into digits and a power of 10
;
; Copyright (c) 2020 Phillip Stevens
; Adapted from am9511/asm/z80/am32__dtoa_base10.asm for the MC68882, 2026 John Scherer
;
; This Source Code Form is subject to the terms of the Mozilla Public
; License, v. 2.0. If a copy of the MPL was not distributed with this
; file, You can obtain one at http://mozilla.org/MPL/2.0/.
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  __dtoa_base10

    EXTERN  asm_mc68882_lop
    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_commands
    EXTERN  asm_mc68882_lstore

    ; enter : dehl' = IEEE float x, positive
    ;
    ; exit  : dehl' = b where x = b * 10^e and 1 <= b < 10. The digit is in the
    ;                 top four bits and the fraction in the other 28.
    ;         c = significant decimal digits
    ;         d = e
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.__dtoa_base10
    exx
    ld a,e
    rla
    ld a,d
    rla                         ; a = exponent
    exx

    ; e = INT((n * 77 + 5) / 256) where n is the power of 2. It is never too
    ; large, and is one too small at most for a normal float.
    sub 126
    ld l,a
    sbc a,a
    ld h,a
    ld b,h
    ld c,l                      ; hl = bc = n
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,bc
    add hl,hl
    add hl,bc
    add hl,hl
    add hl,hl
    add hl,bc                   ; hl = n * 77
    ld bc,5
    add hl,bc
    ld b,h                      ; b = e

.try
    push bc
    ld a,8
    sub b
    ld l,a
    rlca
    sbc a,a
    ld h,a
    ld d,a
    ld e,a                      ; dehl = 8 - e
    ld c,__FPU_OP_FTENTOX
    call asm_mc68882_lop        ; FP0 = 10^(8 - e)
    exx
    ld c,__FPU_OP_FMUL
    call asm_mc68882_fload      ; FP0 = b * 10^8
    exx
    ld de,0x3A80
    ld hl,0                     ; 2^-10, more than the error of 10^(8 - e)
    ld c,__FPU_OP_FADD
    call asm_mc68882_fload
    ld hl,dtoa_commands
    call asm_mc68882_commands   ; drop the rest. The 9 digits are not rounded
                                ; here, dtoa rounds at the digit it stops at.
    ld de,0x3EBE
    ld hl,0xBC20                ; 10^8 / 2^28 exactly
    ld c,__FPU_OP_FDIV
    call asm_mc68882_fload      ; FP0 = b * 2^28
    ld de,0x4F00
    ld hl,0                     ; 2^31, the FPU only has signed longs
    ld c,__FPU_OP_FSUB
    call asm_mc68882_fload
    call asm_mc68882_lstore
    pop bc

    ld a,d
    xor 0x80                    ; and 2^31 back
    ld d,a
    cp 0x10
    jr NC,large_enough
    dec b                       ; b is less than 1
    jr try

.large_enough
    cp 0xA0
    jr C,below_ten
    ld de,0x1000                ; it was rounded up to 10
    ld hl,0
    inc b

.below_ten
    inc hl                      ; a little above, so that a digit is never
    ld a,h                      ; cut off just below what it should be
    or l
    jr NZ,aligned
    inc de

.aligned
    push bc
    exx
    pop de                      ; d = e
    ld c,9
    ret

    SECTION rodata_fp_mc68882

.dtoa_commands
    defw __FPU_FP0_FP0|__FPU_OP_FINTRZ
    defw 0
