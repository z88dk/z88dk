
; _Bool stdc_has_single_bit_us(unsigned short value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_has_single_bit_us

EXTERN asm_stdc_has_single_bit_ui

_stdc_has_single_bit_us:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_has_single_bit_ui
