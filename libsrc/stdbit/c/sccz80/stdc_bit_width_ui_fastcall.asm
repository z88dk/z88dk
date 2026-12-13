
; unsigned int stdc_bit_width_ui(unsigned int value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_bit_width_ui_fastcall

EXTERN asm_stdc_bit_width_ui

defc stdc_bit_width_ui_fastcall = asm_stdc_bit_width_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_bit_width_ui_fastcall
defc _stdc_bit_width_ui_fastcall = stdc_bit_width_ui_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_bit_width_ui_fastcall
defc ___stdc_bit_width_ui_fastcall = stdc_bit_width_ui_fastcall
ENDIF
