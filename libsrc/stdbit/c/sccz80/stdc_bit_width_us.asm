
; unsigned int stdc_bit_width_us(unsigned short value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_bit_width_us

EXTERN asm_stdc_bit_width_ui

defc stdc_bit_width_us = asm_stdc_bit_width_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_bit_width_us
defc _stdc_bit_width_us = stdc_bit_width_us
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_bit_width_us
defc ___stdc_bit_width_us = stdc_bit_width_us
ENDIF
