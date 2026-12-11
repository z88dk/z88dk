
; unsigned int stdc_count_zeros_ul(unsigned long value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_count_zeros_ul

EXTERN asm_stdc_count_zeros_ul

defc stdc_count_zeros_ul = asm_stdc_count_zeros_ul

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_count_zeros_ul
defc _stdc_count_zeros_ul = stdc_count_zeros_ul
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_count_zeros_ul
defc ___stdc_count_zeros_ul = stdc_count_zeros_ul
ENDIF
