SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_udiv8_10
EXTERN __x80_udiv16_10

; 8-bit unsigned divide by ten for x80cc.
;
; enter : a = dividend
; exit  : a = quotient, e = remainder
; uses  : af, de (bc, hl kept)

__x80_udiv8_10:
   push hl
   ld l,a
   ld h,0
   call __x80_udiv16_10
   ld a,l
   pop hl
   ret
