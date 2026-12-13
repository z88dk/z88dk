
; _Bool stdc_has_single_bit_ui(unsigned int value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_has_single_bit_ui_fastcall

EXTERN asm_stdc_has_single_bit_ui

defc _stdc_has_single_bit_ui_fastcall = asm_stdc_has_single_bit_ui
