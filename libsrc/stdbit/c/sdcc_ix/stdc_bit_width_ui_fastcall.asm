
; unsigned int stdc_bit_width_ui(unsigned int value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_width_ui_fastcall

EXTERN asm_stdc_bit_width_ui

defc _stdc_bit_width_ui_fastcall = asm_stdc_bit_width_ui
