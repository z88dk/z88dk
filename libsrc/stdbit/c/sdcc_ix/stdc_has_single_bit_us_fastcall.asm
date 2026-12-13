
; _Bool stdc_has_single_bit_us(unsigned short value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_has_single_bit_us_fastcall

EXTERN asm_stdc_has_single_bit_ui

defc _stdc_has_single_bit_us_fastcall = asm_stdc_has_single_bit_ui
