
; 2014 aralbrec, modified from
; zx spectrum rom @ address $30f0
; http://www.wearmouth.demon.co.uk/zx82.htm

INCLUDE "config_private.inc"

SECTION code_clib
SECTION code_math

PUBLIC l_small_mul_64_32x32, l0_small_mul_64_32x32

l_small_mul_64_32x32:

   ; multiplication of two 32-bit numbers into a 64-bit product
   ;
   ; enter : dehl = 32-bit multiplicand (more zeros = better performance)
   ;         dehl'= 32-bit multiplicand
   ;
   ; exit  : dehl dehl' = 64-bit product
   ;         carry reset
   ;
   ; uses  : af, bc, de, hl, bc', de', hl'

   xor a
   ld bc,hl
   ld l,a
   ld h,a
   push de
   exx
   pop bc
   push hl
   ld l,a
   ld h,a
   exx
   pop de

l0_small_mul_64_32x32:

   ; bc'bc = 32-bit multiplicand
   ; de'de = 32-bit multiplicand
   ; hl'hl = 0

   ; a multiplicand below 65536 is the multiplier of a 16 iteration loop

   exx
   ld a,b
   or c
   exx
   jr z, mul16                 ; bc'bc < 65536

   exx
   ld a,d
   or e
   exx
   jr nz, mul32

   push bc                     ; de'de < 65536: swap the multiplicands
   ld b,d
   ld c,e
   pop de
   exx
   push bc
   ld b,d
   ld c,e
   pop de
   exx

mul16:

   ; bc = 16-bit multiplier, de'de = 32-bit multiplicand, hl'hl = 0

   ld a,16
   or a
   rr b
   rr c

mul16_loop:

   jr nc, mul16_shift

   add hl,de
   exx
   adc hl,de
   exx

mul16_shift:

   exx
   rr h
   rr l
   exx
   rr h
   rr l
   rr b
   rr c

   dec a
   jr nz, mul16_loop

   ; hl'hl bc = 48-bit product

   push bc
   push hl
   exx
   push hl
   exx
   pop hl                      ; hl = bits 32-47
   ld de,0
   exx
   pop de                      ; de' = bits 16-31
   pop hl                      ; hl' = bits 0-15
   exx
   or a
   ret

mul32:

   ld a,b
   ld b,33

   jr start

loop_0:

   jr nc, loop_1

   add hl,de
   exx
   adc hl,de
   exx

loop_1:

   exx
   rr hl
   exx
   rr hl

start:

   exx
   rr bc
   exx
   rra
   rr c

   djnz loop_0

   ; result = hl' hl bc' ac

   push bc
   exx
   ex (sp),hl
   ld h,a
   ld de,bc
   exx
   pop de

   ret
