
; _Bool stdc_has_single_bit_uc(unsigned char value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_has_single_bit_uc

EXTERN asm_stdc_has_single_bit_uc

_stdc_has_single_bit_uc:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_has_single_bit_uc
