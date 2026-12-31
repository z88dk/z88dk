;
; asm_mc68882_pow_callee - x to the power y
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;

    SECTION code_clib
    SECTION code_fp_mc68882

    INCLUDE "mc68882.inc"

    PUBLIC  asm_mc68882_pow_callee

    EXTERN  asm_mc68882_fload
    EXTERN  asm_mc68882_finish
    EXTERN  asm_mc68882_fpclassify
    EXTERN  asm_mc68882_nan

    ; This is 2^(y * log2(x)). The FPU keeps 64 bits of the product, 40 more
    ; than a float, so whole powers come out exact.
    ;
    ; enter : stack = IEEE float x, ret
    ;         dehl = IEEE float y
    ;
    ; exit  : dehl = x^y
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

.asm_mc68882_pow_callee
    exx
    pop bc
    pop hl
    pop de                      ; dehl = x
    push bc
    exx                         ; dehl = y

    ld a,d
    and 0x7F
    or e
    or h
    or l
    jr Z,one                    ; anything to the power 0 is 1

    exx                         ; dehl = x
    call is_one
    ret Z                       ; 1 to any power is 1

    xor a                       ; the sign of the result
    bit 7,d
    jr Z,positive

    ; x is negative, so y has to be an integer, and an odd one gives a
    ; negative result
    res 7,d
    exx
    call parity
    exx
    jr NC,integer
    call asm_mc68882_fpclassify
    rrca
    jp NC,asm_mc68882_nan
    xor a                       ; -0 and -infinity do not mind a fraction
    jr positive

.integer
    ld c,a
    call is_one
    ld a,c
    jr NZ,positive
    exx
    call asm_mc68882_fpclassify
    exx
    cp 3
    ret Z                       ; -1 to the power of infinity is 1
    ld a,c

.positive
    push af
    ld c,__FPU_OP_FLOG2
    call asm_mc68882_fload      ; FP0 = log2(x)
    jr C,failed
    exx                         ; dehl = y
    ld c,__FPU_OP_FMUL
    call asm_mc68882_fload      ; FP0 = y * log2(x)
    jr C,failed

    ld hl,pow_commands
    call asm_mc68882_finish
    pop af
    xor d
    ld d,a
    ret

.failed
    pop af
    jp asm_mc68882_nan

.one
    ld de,0x3F80
    ld hl,0
    ret

    ; enter : dehl = IEEE float
    ;
    ; exit  : z if it is 1
    ;
    ; uses  : af

.is_one
    ld a,d
    cp 0x3F
    ret NZ
    ld a,e
    xor 0x80
    or h
    or l
    ret

    ; enter : dehl = IEEE float, not zero
    ;
    ; exit  : carry clear, a = 0x80 if it is an odd integer, 0 if it is even
    ;         carry set, it is not an integer
    ;
    ; uses  : af, b

.parity
    ld a,e
    rla
    ld a,d
    rla                         ; a = exponent
    cp 127
    ret C                       ; less than 1
    cp 151
    ccf
    ld b,a
    ld a,0
    jr C,even                   ; 2^24 or more, infinity, or NaN

    ld a,150
    sub b
    push de
    push hl
    set 7,e
    ld b,a                      ; bits of fraction
    or a
    jr Z,whole
.shift
    srl e
    rr h
    rr l
    jr C,done                   ; this one is not zero
    djnz shift
.whole
    ld a,l
    and 1
    rrca                        ; a = 0x80 and carry set if odd
    or a
.done
    pop hl
    pop de
    ret

.even
    or a
    ret

    SECTION rodata_fp_mc68882

.pow_commands
    defw __FPU_FP0_FP0|__FPU_OP_FTWOTOX
    defw 0
