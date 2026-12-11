
; unsigned int stdc_first_trailing_one_us(unsigned short value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_first_trailing_one_us

EXTERN asm_stdc_first_trailing_one_ui

defc stdc_first_trailing_one_us = asm_stdc_first_trailing_one_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_first_trailing_one_us
defc _stdc_first_trailing_one_us = stdc_first_trailing_one_us
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_first_trailing_one_us
defc ___stdc_first_trailing_one_us = stdc_first_trailing_one_us
ENDIF
