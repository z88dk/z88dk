
; unsigned int stdc_leading_ones_ui(unsigned int value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_leading_ones_ui

EXTERN asm_stdc_leading_ones_ui

defc stdc_leading_ones_ui = asm_stdc_leading_ones_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_leading_ones_ui
defc _stdc_leading_ones_ui = stdc_leading_ones_ui
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_leading_ones_ui
defc ___stdc_leading_ones_ui = stdc_leading_ones_ui
ENDIF
