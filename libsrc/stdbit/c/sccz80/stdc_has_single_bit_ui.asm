
; _Bool stdc_has_single_bit_ui(unsigned int value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_has_single_bit_ui

EXTERN asm_stdc_has_single_bit_ui

defc stdc_has_single_bit_ui = asm_stdc_has_single_bit_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_has_single_bit_ui
defc _stdc_has_single_bit_ui = stdc_has_single_bit_ui
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_has_single_bit_ui
defc ___stdc_has_single_bit_ui = stdc_has_single_bit_ui
ENDIF
