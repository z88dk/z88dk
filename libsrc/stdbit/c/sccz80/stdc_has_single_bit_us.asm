
; _Bool stdc_has_single_bit_us(unsigned short value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_has_single_bit_us

EXTERN asm_stdc_has_single_bit_ui

defc stdc_has_single_bit_us = asm_stdc_has_single_bit_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_has_single_bit_us
defc _stdc_has_single_bit_us = stdc_has_single_bit_us
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_has_single_bit_us
defc ___stdc_has_single_bit_us = stdc_has_single_bit_us
ENDIF
