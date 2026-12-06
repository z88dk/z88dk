SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_memzero
EXTERN asm_memset

; Zero fill for x80cc, mapped onto z88dk asm_memset.
;
; enter : hl = destination, bc = count
; exit  : -
; uses  : af, bc, hl (de kept)

__x80_memzero:
   push de
   ld e,0
   call asm_memset
   pop de
   ret
