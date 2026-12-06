SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_shl16
EXTERN l_asl

; 16-bit shift left for x80cc, mapped onto z88dk l_asl (which takes the value in DE and the count in HL).
;
; enter : hl = value, e = count
; exit  : hl = shifted value
; uses  : af, hl (bc and de kept)

__x80_shl16:
   push bc
   push de
   ex de,hl
   call l_asl
   pop de
   pop bc
   ret
