
; unsigned int stdc_count_zeros_ul(unsigned long value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_count_zeros_ul

EXTERN asm_stdc_count_zeros_ul

_stdc_count_zeros_ul:

   pop af
   pop hl
   pop de
   
   push de
   push hl
   push af

   jp asm_stdc_count_zeros_ul
