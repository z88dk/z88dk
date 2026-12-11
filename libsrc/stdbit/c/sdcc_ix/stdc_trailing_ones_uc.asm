
; unsigned int stdc_trailing_ones_uc(unsigned char value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_trailing_ones_uc

EXTERN asm_stdc_trailing_ones_uc

_stdc_trailing_ones_uc:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_trailing_ones_uc
