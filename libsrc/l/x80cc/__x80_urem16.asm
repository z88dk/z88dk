SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_urem16
EXTERN l_div_u

; 16-bit unsigned remainder for x80cc, mapped onto z88dk l_div_u.
;
; enter : hl = dividend, de = divisor
; exit  : hl = remainder
; uses  : af, de, hl (bc kept)

__x80_urem16:
   push bc
   ex de,hl
   call l_div_u
   ex de,hl
   pop bc
   ret
