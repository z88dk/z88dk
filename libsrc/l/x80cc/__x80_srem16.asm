SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_srem16
EXTERN l_div

; 16-bit signed remainder for x80cc, mapped onto z88dk l_div.
;
; enter : hl = dividend, de = divisor
; exit  : hl = remainder, the sign of the dividend
; uses  : af, de, hl (bc kept)

__x80_srem16:
   push bc
   ex de,hl
   call l_div
   ex de,hl
   pop bc
   ret
