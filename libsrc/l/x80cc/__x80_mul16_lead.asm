SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_mul16_lead
EXTERN l_mult

; 16-bit product of BC and an unsigned byte for x80cc, mapped onto z88dk l_mult.
;
; enter : bc = multiplicand, a = multiplier (hl = bc on entry, not read)
; exit  : hl = product
; uses  : af, hl (bc and de kept)

__x80_mul16_lead:
   push bc
   push de
   ld e,a
   ld d,0
   ld h,b
   ld l,c
   call l_mult
   pop de
   pop bc
   ret
