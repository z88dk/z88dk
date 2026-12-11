
; unsigned int stdc_bit_floor_ui(unsigned int value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_floor_ui

EXTERN asm_stdc_bit_floor_ui

_stdc_bit_floor_ui:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_bit_floor_ui
