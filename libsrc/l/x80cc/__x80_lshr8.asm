SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_lshr8

; 8-bit shift right, logical for x80cc: L shifted by E, H and D untouched.
;
; enter : l = value, e = count
; exit  : l = shifted value
; uses  : af, e

__x80_lshr8:
   xor a
   or e
   ret z
   ld a,l
.loop
   or a
   rra
   dec e
   jp nz,loop
   ld l,a
   ret
