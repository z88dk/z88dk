
; unsigned int stdc_bit_width_ul(unsigned long value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_bit_width_ul_fastcall

EXTERN asm_stdc_bit_width_ul

defc stdc_bit_width_ul_fastcall = asm_stdc_bit_width_ul

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_bit_width_ul_fastcall
defc _stdc_bit_width_ul_fastcall = stdc_bit_width_ul_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_bit_width_ul_fastcall
defc ___stdc_bit_width_ul_fastcall = stdc_bit_width_ul_fastcall
ENDIF
