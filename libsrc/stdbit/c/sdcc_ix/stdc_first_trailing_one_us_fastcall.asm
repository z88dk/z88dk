
; unsigned int stdc_first_trailing_one_us(unsigned short value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_first_trailing_one_us_fastcall

EXTERN asm_stdc_first_trailing_one_ui

defc _stdc_first_trailing_one_us_fastcall = asm_stdc_first_trailing_one_ui
