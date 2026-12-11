
; _Bool stdc_has_single_bit_ul(unsigned long value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_has_single_bit_ul_fastcall

EXTERN asm_stdc_has_single_bit_ul

defc stdc_has_single_bit_ul_fastcall = asm_stdc_has_single_bit_ul

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_has_single_bit_ul_fastcall
defc _stdc_has_single_bit_ul_fastcall = stdc_has_single_bit_ul_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_has_single_bit_ul_fastcall
defc ___stdc_has_single_bit_ul_fastcall = stdc_has_single_bit_ul_fastcall
ENDIF
