; 2000 djm
; 2007 aralbrec - use bcbc' rather than bytes indexed by ix per djm suggestion
; 2020 feilipu - demote uint16_t
; 2026 smaller operand is the multiplier, loop only over its non-zero bytes

SECTION code_clib
SECTION code_math

EXTERN l_mulu_32_16x16

PUBLIC l_small_mul_32_32x32, l0_small_mul_32_32x32

l0_small_mul_32_16x16:

    ; multiplication of two 16-bit numbers into a 32-bit product
    ;
    ; enter : hl'= 16-bit multiplier   = y
    ;         hl = 16-bit multiplicand = x
    ;         (the product is symmetric, so either set may be in view)
    ;
    ; exit  : dehl = 32-bit product
    ;         carry reset
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

    push hl
    exx
    pop de
    jp l_mulu_32_16x16

l_small_mul_32_32x32:

    ; multiplication of two 32-bit numbers into a 32-bit product
    ;
    ; enter : dehl = 32-bit multiplicand
    ;         dehl'= 32-bit multiplier
    ;
    ; exit  : dehl = 32-bit product
    ;         carry reset
    ;
    ; uses  : af, bc, de, hl, bc', de', hl'

    ld a,e
    or d
    exx

    or e
    or d
    jr Z,l0_small_mul_32_16x16  ; demote if both are uint16_t

    xor a
    push hl
    exx
    ld bc,hl
    pop hl
    push de
    ex de,hl
    ld l,a
    ld h,a
    exx
    pop bc
    ld l,a
    ld h,a

l0_small_mul_32_32x32:

    ; dede' = 32-bit multiplicand
    ; bcbc' = 32-bit multiplier
    ; hlhl' = 0

    ; one pass per multiplier byte up to the top non-zero one

    ld a,b
    ld b,32
    or a
    jr nz, loop_0               ; a = multiplier bits 24-31, carry reset
    ld b,24
    or c
    jr nz, loop_z
    exx
    or b
    exx
    ld b,16
    jr nz, loop_z
    ld b,8

loop_z:

    xor a

loop_0:

    rra
    rr c
    exx
    rr b
    rr c
    jr nc, loop_1

    add hl,de
    exx
    adc hl,de
    exx

loop_1:

    sla e
    rl d
    exx
    rl de

    djnz loop_0

    push hl
    exx
    pop de

    or a
    ret
