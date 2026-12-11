
; unsigned int stdc_count_zeros_ul(unsigned long value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_count_zeros_ul_fastcall

EXTERN asm_stdc_count_zeros_ul

defc stdc_count_zeros_ul_fastcall = asm_stdc_count_zeros_ul

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_count_zeros_ul_fastcall
defc _stdc_count_zeros_ul_fastcall = stdc_count_zeros_ul_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_count_zeros_ul_fastcall
defc ___stdc_count_zeros_ul_fastcall = stdc_count_zeros_ul_fastcall
ENDIF
