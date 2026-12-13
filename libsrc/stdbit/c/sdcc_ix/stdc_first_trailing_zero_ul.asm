
; unsigned int stdc_first_trailing_zero_ul(unsigned long value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_first_trailing_zero_ul

EXTERN asm_stdc_first_trailing_zero_ul

_stdc_first_trailing_zero_ul:

   pop af
   pop hl
   pop de
   
   push de
   push hl
   push af

   jp asm_stdc_first_trailing_zero_ul
