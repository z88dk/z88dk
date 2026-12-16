
; 2018 feilipu
; 2026 8-bit multiplier with leading zero skip

SECTION code_clib
SECTION code_math

PUBLIC l_small_mul_32_16x16

l_small_mul_32_16x16:

    ; multiplication of two 16-bit numbers into a 32-bit product
    ;
    ; enter : de = 16-bit multiplicand
    ;         hl = 16-bit multiplicand
    ;
    ; exit  : dehl = 32-bit product
    ;         carry reset
    ;
    ; uses  : af, bc, de, hl

    ld a,d
    or a
    jr z, eight_bit             ; de < 256 is the multiplier

    ld a,h
    or a
    jr nz, sixteen_bit

    ex de,hl                    ; hl < 256 is the multiplier

eight_bit:

    ; e = 8-bit multiplier, hl = multiplicand

    ld bc,hl
    ld d,e
    ld e,a
    ld hl,0
    ld a,8

    ; While the product is zero a clear bit shifts nothing: start at the
    ; top set bit, where the product becomes the multiplicand.

lz_loop:

    sla d
    jr c, lz_found
    dec a
    jr nz, lz_loop
    ret                         ; zero multiplier: dehl = 0, carry reset

lz_found:

    ld hl,bc
    jr loop_1

sixteen_bit:

    ld bc,hl

    ld a,16
    ld hl,0

loop_0:
    ; bc = 16-bit multiplicand
    ; de = 16-bit multiplicand
    ;  a = iterations

    add hl,hl
    rl de

    jp NC,loop_1
    add hl,bc
    jp NC,loop_1
    inc de

loop_1:
    dec a
    jp NZ,loop_0

    or a
    ret
