SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_sp

; The stack pointer for x80cc, as it stood before the call.
;
; enter : -
; exit  : hl = sp
; uses  : af, hl

__x80_sp:
   ld hl,0
   add hl,sp
   ret
