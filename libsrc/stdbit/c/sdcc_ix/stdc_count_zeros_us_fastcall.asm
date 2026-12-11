
; unsigned int stdc_count_zeros_us(unsigned short value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_count_zeros_us_fastcall

EXTERN asm_stdc_count_zeros_ui

defc _stdc_count_zeros_us_fastcall = asm_stdc_count_zeros_ui
