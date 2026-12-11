
; unsigned int stdc_trailing_zeros_ul(unsigned long value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_trailing_zeros_ul

EXTERN asm_stdc_trailing_zeros_ul

_stdc_trailing_zeros_ul:

   pop af
   pop hl
   pop de
   
   push de
   push hl
   push af

   jp asm_stdc_trailing_zeros_ul
