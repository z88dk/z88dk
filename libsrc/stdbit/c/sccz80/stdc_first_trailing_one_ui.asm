
; unsigned int stdc_first_trailing_one_ui(unsigned int value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_first_trailing_one_ui

EXTERN asm_stdc_first_trailing_one_ui

defc stdc_first_trailing_one_ui = asm_stdc_first_trailing_one_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_first_trailing_one_ui
defc _stdc_first_trailing_one_ui = stdc_first_trailing_one_ui
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_first_trailing_one_ui
defc ___stdc_first_trailing_one_ui = stdc_first_trailing_one_ui
ENDIF
