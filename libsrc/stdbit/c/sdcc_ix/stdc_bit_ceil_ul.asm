
; unsigned long stdc_bit_ceil_ul(unsigned long value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_ceil_ul

EXTERN asm_stdc_bit_ceil_ul

_stdc_bit_ceil_ul:

   pop af
   pop hl
   pop de
   
   push de
   push hl
   push af

   jp asm_stdc_bit_ceil_ul
