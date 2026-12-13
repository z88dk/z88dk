
; unsigned int stdc_first_trailing_zero_us(unsigned short value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_first_trailing_zero_us

EXTERN asm_stdc_first_trailing_zero_ui

_stdc_first_trailing_zero_us:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_first_trailing_zero_ui
