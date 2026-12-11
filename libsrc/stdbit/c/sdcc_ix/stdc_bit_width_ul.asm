
; unsigned int stdc_bit_width_ul(unsigned long value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_width_ul

EXTERN asm_stdc_bit_width_ul

_stdc_bit_width_ul:

   pop af
   pop hl
   pop de
   
   push de
   push hl
   push af

   jp asm_stdc_bit_width_ul
