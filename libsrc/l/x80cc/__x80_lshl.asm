SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_lshl
EXTERN l_long_asl

; 32-bit shift left for x80cc, mapped onto z88dk l_long_asl (count in L, the long on the stack).
;
; enter : de:hl = value, bc = count
; exit  : de:hl = shifted value
; uses  : af, bc, de, hl

__x80_lshl:
   push de
   push hl
   ld l,c
   call l_long_asl
   ret
