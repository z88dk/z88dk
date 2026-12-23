SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_srem16_10
EXTERN __x80_sdiv16_10

; 16-bit signed remainder by ten for x80cc.
;
; enter : hl = dividend
; exit  : hl = remainder, de = quotient
; uses  : af, de, hl (bc kept)

__x80_srem16_10:
   call __x80_sdiv16_10
   ex de,hl
   ret
