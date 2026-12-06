SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_mul16_sbyte
EXTERN l_mult

; 16-bit product of BC and a signed byte for x80cc, mapped onto z88dk l_mult.
;
; enter : bc = multiplicand, a = multiplier, a signed byte
; exit  : hl = product
; uses  : af, hl (bc and de kept)

__x80_mul16_sbyte:
   push bc
   push de
   ld e,a
   rla
   sbc a,a
   ld d,a
   ld h,b
   ld l,c
   call l_mult
   pop de
   pop bc
   ret
