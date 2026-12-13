
; unsigned short stdc_bit_floor_us(unsigned short value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_bit_floor_us_fastcall

EXTERN asm_stdc_bit_floor_ui

defc stdc_bit_floor_us_fastcall = asm_stdc_bit_floor_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_bit_floor_us_fastcall
defc _stdc_bit_floor_us_fastcall = stdc_bit_floor_us_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_bit_floor_us_fastcall
defc ___stdc_bit_floor_us_fastcall = stdc_bit_floor_us_fastcall
ENDIF
