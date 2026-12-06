SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_mcpy_6
EXTERN asm_memcpy

; Copy of 6 bytes for x80cc, mapped onto z88dk asm_memcpy.
;
; enter : hl = destination, de = source
; exit  : hl = destination
; uses  : af, de, hl (bc kept)

__x80_mcpy_6:
   push bc
   ld bc,6
   ex de,hl
   call asm_memcpy
   pop bc
   ret
