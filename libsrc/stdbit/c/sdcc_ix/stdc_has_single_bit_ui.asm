
; _Bool stdc_has_single_bit_ui(unsigned int value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_has_single_bit_ui

EXTERN asm_stdc_has_single_bit_ui

_stdc_has_single_bit_ui:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_has_single_bit_ui
