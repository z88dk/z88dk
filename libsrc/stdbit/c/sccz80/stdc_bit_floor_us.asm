
; unsigned short stdc_bit_floor_us(unsigned short value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_bit_floor_us

EXTERN asm_stdc_bit_floor_ui

defc stdc_bit_floor_us = asm_stdc_bit_floor_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_bit_floor_us
defc _stdc_bit_floor_us = stdc_bit_floor_us
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_bit_floor_us
defc ___stdc_bit_floor_us = stdc_bit_floor_us
ENDIF
