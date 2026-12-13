
; unsigned int stdc_first_leading_one_ul(unsigned long value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_first_leading_one_ul_fastcall

EXTERN asm_stdc_first_leading_one_ul

defc _stdc_first_leading_one_ul_fastcall = asm_stdc_first_leading_one_ul
