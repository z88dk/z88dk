
; unsigned int stdc_leading_ones_ul(unsigned long value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_leading_ones_ul

EXTERN asm_stdc_leading_ones_ul

defc stdc_leading_ones_ul = asm_stdc_leading_ones_ul

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_leading_ones_ul
defc _stdc_leading_ones_ul = stdc_leading_ones_ul
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_leading_ones_ul
defc ___stdc_leading_ones_ul = stdc_leading_ones_ul
ENDIF
