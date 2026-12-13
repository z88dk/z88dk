
; unsigned int stdc_trailing_zeros_us(unsigned short value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_trailing_zeros_us

EXTERN asm_stdc_trailing_zeros_ui

_stdc_trailing_zeros_us:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_trailing_zeros_ui
