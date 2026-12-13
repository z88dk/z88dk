
; unsigned int stdc_count_zeros_uc(unsigned char value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_count_zeros_uc

EXTERN asm_stdc_count_zeros_uc

_stdc_count_zeros_uc:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_count_zeros_uc
