
; unsigned int stdc_leading_zeros_ul(unsigned long value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_leading_zeros_ul_fastcall

EXTERN asm_stdc_leading_zeros_ul

defc _stdc_leading_zeros_ul_fastcall = asm_stdc_leading_zeros_ul
