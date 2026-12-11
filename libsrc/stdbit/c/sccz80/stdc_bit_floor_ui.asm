
; unsigned int stdc_bit_floor_ui(unsigned int value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_bit_floor_ui

EXTERN asm_stdc_bit_floor_ui

defc stdc_bit_floor_ui = asm_stdc_bit_floor_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_bit_floor_ui
defc _stdc_bit_floor_ui = stdc_bit_floor_ui
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_bit_floor_ui
defc ___stdc_bit_floor_ui = stdc_bit_floor_ui
ENDIF
