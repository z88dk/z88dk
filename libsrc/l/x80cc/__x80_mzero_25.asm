SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_mzero_25
EXTERN asm_memset

; Zero fill of 25 bytes for x80cc, mapped onto z88dk asm_memset.
;
; enter : hl = destination
; exit  : -
; uses  : af, hl (bc and de kept)

__x80_mzero_25:
   push bc
   push de
   ld bc,25
   ld e,0
   call asm_memset
   pop de
   pop bc
   ret
