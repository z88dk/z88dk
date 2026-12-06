SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_sdiv16
EXTERN l_div

; 16-bit signed divide for x80cc, mapped onto z88dk l_div.
;
; enter : hl = dividend, de = divisor
; exit  : hl = quotient
; uses  : af, de, hl (bc kept)

__x80_sdiv16:
   push bc
   ex de,hl
   call l_div
   pop bc
   ret
