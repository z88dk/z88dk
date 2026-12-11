
; unsigned int stdc_first_trailing_zero_ui(unsigned int value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_first_trailing_zero_ui_fastcall

EXTERN asm_stdc_first_trailing_zero_ui

defc _stdc_first_trailing_zero_ui_fastcall = asm_stdc_first_trailing_zero_ui
