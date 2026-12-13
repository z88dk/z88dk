
; unsigned short stdc_bit_ceil_us(unsigned short value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_ceil_us

EXTERN asm_stdc_bit_ceil_ui

_stdc_bit_ceil_us:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_bit_ceil_ui
