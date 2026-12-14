; 2000 djm
; 2014 aralbrec - special case for 8-bit multiplicands

SECTION code_clib
SECTION code_math

PUBLIC l_small_mul_16_16x16, l_small_mul_16_16x8

l_small_mul_16_16x16:

   ; multiplication of two 16-bit numbers into a 16-bit product
   ;
   ; enter : de = 16-bit multiplicand
   ;         hl = 16-bit multiplicand
   ;
   ; exit  : hl = 16-bit product
   ;         carry reset
   ;
   ; uses  : af, bc, de, hl

   inc h
   dec h
   jr z, eight_bit_1

   inc d
   dec d
   jr z, eight_bit_0

   ld c,l
   ld a,h
   ld b,16

   ld hl,0

loop_16:

   add hl,hl
   rl c
   rla
   jr nc, loop_16_1
   add hl,de

loop_16_1:

   djnz loop_16
   or a
   ret

eight_bit_0:

   ex de,hl

eight_bit_1:

l_small_mul_16_16x8:

   ; multiplication of a 16-bit number by an 8-bit number into 16-bit product
   ;
   ; enter :  l = 8-bit multiplicand
   ;         de = 16-bit multiplicand
   ;
   ; exit  : hl = 16-bit product
   ;         carry reset
   ;
   ; uses  : af, bc, hl

   ld a,l
   ld b,8

   ; Skip leading zero bits of the 8-bit multiplier: while the partial
   ; product is zero a clear bit shifts nothing, so start at the top set
   ; bit. Each skipped bit costs add a,a / jr / djnz instead of a full
   ; shift-add iteration.

skip:

   add a,a
   jr c, first_bit
   djnz skip

   ld hl,0
   ret

first_bit:

   ld hl,de
   dec b
   jr z, done

loop_8:

   add hl,hl
   add a,a
   jr nc, loop_8_1
   add hl,de

loop_8_1:

   djnz loop_8

done:

   or a
   ret
