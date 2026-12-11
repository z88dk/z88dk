
; unsigned int stdc_first_trailing_zero_ui(unsigned int value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_first_trailing_zero_ui

EXTERN asm_stdc_first_trailing_zero_ui

_stdc_first_trailing_zero_ui:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_first_trailing_zero_ui
