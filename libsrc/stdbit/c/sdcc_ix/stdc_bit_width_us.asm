
; unsigned int stdc_bit_width_us(unsigned short value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_width_us

EXTERN asm_stdc_bit_width_ui

_stdc_bit_width_us:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_bit_width_ui
