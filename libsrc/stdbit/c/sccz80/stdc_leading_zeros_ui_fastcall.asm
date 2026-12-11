
; unsigned int stdc_leading_zeros_ui(unsigned int value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_leading_zeros_ui_fastcall

EXTERN asm_stdc_leading_zeros_ui

defc stdc_leading_zeros_ui_fastcall = asm_stdc_leading_zeros_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_leading_zeros_ui_fastcall
defc _stdc_leading_zeros_ui_fastcall = stdc_leading_zeros_ui_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_leading_zeros_ui_fastcall
defc ___stdc_leading_zeros_ui_fastcall = stdc_leading_zeros_ui_fastcall
ENDIF
