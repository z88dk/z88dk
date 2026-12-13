
; unsigned int stdc_trailing_ones_ui(unsigned int value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_trailing_ones_ui

EXTERN asm_stdc_trailing_ones_ui

defc stdc_trailing_ones_ui = asm_stdc_trailing_ones_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_trailing_ones_ui
defc _stdc_trailing_ones_ui = stdc_trailing_ones_ui
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_trailing_ones_ui
defc ___stdc_trailing_ones_ui = stdc_trailing_ones_ui
ENDIF
