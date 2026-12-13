
; _Bool stdc_has_single_bit_ul(unsigned long value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_has_single_bit_ul

EXTERN asm_stdc_has_single_bit_ul

_stdc_has_single_bit_ul:

   pop af
   pop hl
   pop de
   
   push de
   push hl
   push af

   jp asm_stdc_has_single_bit_ul
