
; unsigned int stdc_count_ones_us(unsigned short value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_count_ones_us

EXTERN asm_stdc_count_ones_ui

_stdc_count_ones_us:

   pop af
   pop hl
   
   push hl
   push af

   jp asm_stdc_count_ones_ui
