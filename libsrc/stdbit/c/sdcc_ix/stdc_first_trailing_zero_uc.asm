
; unsigned int stdc_first_trailing_zero_uc(unsigned char value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_first_trailing_zero_uc

EXTERN asm_stdc_first_trailing_zero_uc

_stdc_first_trailing_zero_uc:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_first_trailing_zero_uc
