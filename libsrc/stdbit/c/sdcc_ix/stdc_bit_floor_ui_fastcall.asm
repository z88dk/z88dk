
; unsigned int stdc_bit_floor_ui(unsigned int value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_floor_ui_fastcall

EXTERN asm_stdc_bit_floor_ui

defc _stdc_bit_floor_ui_fastcall = asm_stdc_bit_floor_ui
