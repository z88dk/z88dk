
; unsigned int stdc_trailing_zeros_ul(unsigned long value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_trailing_zeros_ul

EXTERN asm_stdc_trailing_zeros_ul

defc stdc_trailing_zeros_ul = asm_stdc_trailing_zeros_ul

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_trailing_zeros_ul
defc _stdc_trailing_zeros_ul = stdc_trailing_zeros_ul
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_trailing_zeros_ul
defc ___stdc_trailing_zeros_ul = stdc_trailing_zeros_ul
ENDIF
