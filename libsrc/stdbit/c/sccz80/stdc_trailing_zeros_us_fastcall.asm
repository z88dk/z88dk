
; unsigned int stdc_trailing_zeros_us(unsigned short value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_trailing_zeros_us_fastcall

EXTERN asm_stdc_trailing_zeros_ui

defc stdc_trailing_zeros_us_fastcall = asm_stdc_trailing_zeros_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_trailing_zeros_us_fastcall
defc _stdc_trailing_zeros_us_fastcall = stdc_trailing_zeros_us_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_trailing_zeros_us_fastcall
defc ___stdc_trailing_zeros_us_fastcall = stdc_trailing_zeros_us_fastcall
ENDIF
