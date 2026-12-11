
; unsigned long stdc_bit_ceil_ul(unsigned long value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_ceil_ul_fastcall

EXTERN asm_stdc_bit_ceil_ul

defc _stdc_bit_ceil_ul_fastcall = asm_stdc_bit_ceil_ul
