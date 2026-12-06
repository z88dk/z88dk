SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_lashr
EXTERN l_long_asr

; 32-bit shift right, arithmetic for x80cc, mapped onto z88dk l_long_asr (count in L, the long on the stack).
;
; enter : de:hl = value, bc = count
; exit  : de:hl = shifted value
; uses  : af, bc, de, hl

__x80_lashr:
   push de
   push hl
   ld l,c
   call l_long_asr
   ret
