
; unsigned int stdc_trailing_ones_us(unsigned short value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_trailing_ones_us_fastcall

EXTERN asm_stdc_trailing_ones_ui

defc _stdc_trailing_ones_us_fastcall = asm_stdc_trailing_ones_ui
