
; unsigned int stdc_first_trailing_zero_us(unsigned short value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_first_trailing_zero_us_fastcall

EXTERN asm_stdc_first_trailing_zero_ui

defc stdc_first_trailing_zero_us_fastcall = asm_stdc_first_trailing_zero_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_first_trailing_zero_us_fastcall
defc _stdc_first_trailing_zero_us_fastcall = stdc_first_trailing_zero_us_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_first_trailing_zero_us_fastcall
defc ___stdc_first_trailing_zero_us_fastcall = stdc_first_trailing_zero_us_fastcall
ENDIF
