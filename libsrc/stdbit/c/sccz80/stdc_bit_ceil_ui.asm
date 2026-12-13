
; unsigned int stdc_bit_ceil_ui(unsigned int value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_bit_ceil_ui

EXTERN asm_stdc_bit_ceil_ui

defc stdc_bit_ceil_ui = asm_stdc_bit_ceil_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_bit_ceil_ui
defc _stdc_bit_ceil_ui = stdc_bit_ceil_ui
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_bit_ceil_ui
defc ___stdc_bit_ceil_ui = stdc_bit_ceil_ui
ENDIF
