
; unsigned int stdc_trailing_ones_ul(unsigned long value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_trailing_ones_ul_fastcall

EXTERN asm_stdc_trailing_ones_ul

defc _stdc_trailing_ones_ul_fastcall = asm_stdc_trailing_ones_ul
