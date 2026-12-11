
; unsigned int stdc_first_trailing_zero_ul(unsigned long value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_first_trailing_zero_ul_fastcall

EXTERN asm_stdc_first_trailing_zero_ul

defc stdc_first_trailing_zero_ul_fastcall = asm_stdc_first_trailing_zero_ul

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_first_trailing_zero_ul_fastcall
defc _stdc_first_trailing_zero_ul_fastcall = stdc_first_trailing_zero_ul_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_first_trailing_zero_ul_fastcall
defc ___stdc_first_trailing_zero_ul_fastcall = stdc_first_trailing_zero_ul_fastcall
ENDIF
