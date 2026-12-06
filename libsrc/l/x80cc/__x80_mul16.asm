SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_mul16
EXTERN l_mult

; 16-bit multiply for x80cc: HL = HL * DE, mapped onto z88dk l_mult.
;
; enter : hl = multiplicand, de = multiplier
; exit  : hl = product
; uses  : af, hl (bc and de kept)

__x80_mul16:
   push bc
   push de
   call l_mult
   pop de
   pop bc
   ret
