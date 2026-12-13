
; unsigned int stdc_trailing_zeros_us(unsigned short value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_trailing_zeros_us

EXTERN asm_stdc_trailing_zeros_ui

defc stdc_trailing_zeros_us = asm_stdc_trailing_zeros_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_trailing_zeros_us
defc _stdc_trailing_zeros_us = stdc_trailing_zeros_us
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_trailing_zeros_us
defc ___stdc_trailing_zeros_us = stdc_trailing_zeros_us
ENDIF
