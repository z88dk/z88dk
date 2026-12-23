SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_urem16_10
EXTERN __x80_udiv16_10

; 16-bit unsigned remainder by ten for x80cc.
;
; enter : hl = dividend
; exit  : hl = remainder, de = quotient
; uses  : af, de, hl (bc kept)

__x80_urem16_10:
   call __x80_udiv16_10
   ex de,hl
   ret
