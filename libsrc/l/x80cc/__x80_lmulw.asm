SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_lmulw
EXTERN l_mult_ulong

; 32-bit product of two unsigned 16-bit numbers for x80cc, mapped onto z88dk l_mult_ulong.
;
; enter : hl = multiplicand, de = multiplier
; exit  : de:hl = product
; uses  : af, de, hl (bc kept)

__x80_lmulw:
   push bc
   call l_mult_ulong
   pop bc
   ret
