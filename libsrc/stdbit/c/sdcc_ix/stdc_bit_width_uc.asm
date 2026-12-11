
; unsigned int stdc_bit_width_uc(unsigned char value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_width_uc

EXTERN asm_stdc_bit_width_uc

_stdc_bit_width_uc:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_bit_width_uc
