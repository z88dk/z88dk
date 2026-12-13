
; unsigned int stdc_bit_ceil_ui(unsigned int value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_ceil_ui

EXTERN asm_stdc_bit_ceil_ui

_stdc_bit_ceil_ui:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_bit_ceil_ui
