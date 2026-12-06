SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_mul16_byte
EXTERN l_mult

; HL * 256 + BC * A for x80cc, mapped onto z88dk l_mult: one step of a multiplication by a byte.
;
; enter : hl = the product so far, bc = multiplicand, a = the next multiplier byte
; exit  : hl = hl * 256 + bc * a
; uses  : af, hl (bc and de kept)

__x80_mul16_byte:
   push bc
   push de
   push hl
   ld e,a
   ld d,0
   ld h,b
   ld l,c
   call l_mult
   ex de,hl
   pop hl
   ld h,l
   ld l,0
   add hl,de
   pop de
   pop bc
   ret
