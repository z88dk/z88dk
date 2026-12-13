
; unsigned int stdc_first_trailing_zero_ui(unsigned int value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_first_trailing_zero_ui_fastcall

EXTERN asm_stdc_first_trailing_zero_ui

defc stdc_first_trailing_zero_ui_fastcall = asm_stdc_first_trailing_zero_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_first_trailing_zero_ui_fastcall
defc _stdc_first_trailing_zero_ui_fastcall = stdc_first_trailing_zero_ui_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_first_trailing_zero_ui_fastcall
defc ___stdc_first_trailing_zero_ui_fastcall = stdc_first_trailing_zero_ui_fastcall
ENDIF
