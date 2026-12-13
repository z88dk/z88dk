
; unsigned int stdc_first_trailing_zero_ul(unsigned long value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_first_trailing_zero_ul

EXTERN asm_stdc_first_trailing_zero_ul

defc stdc_first_trailing_zero_ul = asm_stdc_first_trailing_zero_ul

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_first_trailing_zero_ul
defc _stdc_first_trailing_zero_ul = stdc_first_trailing_zero_ul
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_first_trailing_zero_ul
defc ___stdc_first_trailing_zero_ul = stdc_first_trailing_zero_ul
ENDIF
