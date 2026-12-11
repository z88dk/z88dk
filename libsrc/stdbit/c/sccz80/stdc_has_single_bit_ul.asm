
; _Bool stdc_has_single_bit_ul(unsigned long value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_has_single_bit_ul

EXTERN asm_stdc_has_single_bit_ul

defc stdc_has_single_bit_ul = asm_stdc_has_single_bit_ul

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_has_single_bit_ul
defc _stdc_has_single_bit_ul = stdc_has_single_bit_ul
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_has_single_bit_ul
defc ___stdc_has_single_bit_ul = stdc_has_single_bit_ul
ENDIF
