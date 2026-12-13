
; unsigned int stdc_trailing_zeros_ui(unsigned int value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_trailing_zeros_ui

EXTERN asm_stdc_trailing_zeros_ui

_stdc_trailing_zeros_ui:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_trailing_zeros_ui
