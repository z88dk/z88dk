
; unsigned long stdc_bit_floor_ul(unsigned long value)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_floor_ul

EXTERN asm_stdc_bit_floor_ul

_stdc_bit_floor_ul:

   pop af
   pop hl
   pop de
   
   push de
   push hl
   push af

   jp asm_stdc_bit_floor_ul
