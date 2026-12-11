
; unsigned int stdc_leading_zeros_ui(unsigned int value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_leading_zeros_ui_fastcall

EXTERN asm_stdc_leading_zeros_ui

defc _stdc_leading_zeros_ui_fastcall = asm_stdc_leading_zeros_ui
