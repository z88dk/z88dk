SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_memcpy
EXTERN asm_memcpy

; Copy for x80cc, mapped onto z88dk asm_memcpy (which takes the source in HL and the destination in DE).
;
; enter : hl = destination, de = source, bc = count
; exit  : hl = destination
; uses  : af, bc, de

__x80_memcpy:
   ex de,hl
   jp asm_memcpy
