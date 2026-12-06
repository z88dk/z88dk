SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_udiv16
EXTERN l_div_u

; 16-bit unsigned divide for x80cc, mapped onto z88dk l_div_u (which takes the dividend in DE).
;
; enter : hl = dividend, de = divisor
; exit  : hl = quotient, de = remainder
; uses  : af, de, hl (bc kept)

__x80_udiv16:
   push bc
   ex de,hl
   call l_div_u
   pop bc
   ret
