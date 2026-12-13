
; unsigned int stdc_bit_width_ul(unsigned long value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_width_ul_fastcall

EXTERN asm_stdc_bit_width_ul

defc _stdc_bit_width_ul_fastcall = asm_stdc_bit_width_ul
