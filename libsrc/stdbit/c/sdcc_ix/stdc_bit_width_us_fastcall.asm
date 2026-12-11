
; unsigned int stdc_bit_width_us(unsigned short value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_width_us_fastcall

EXTERN asm_stdc_bit_width_ui

defc _stdc_bit_width_us_fastcall = asm_stdc_bit_width_ui
