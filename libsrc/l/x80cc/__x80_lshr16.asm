SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_lshr16
EXTERN l_asr_u

; 16-bit shift right, logical for x80cc, mapped onto z88dk l_asr_u (which takes the value in DE and the count in HL).
;
; enter : hl = value, e = count
; exit  : hl = shifted value
; uses  : af, hl (bc and de kept)

__x80_lshr16:
   push bc
   push de
   ex de,hl
   call l_asr_u
   pop de
   pop bc
   ret
