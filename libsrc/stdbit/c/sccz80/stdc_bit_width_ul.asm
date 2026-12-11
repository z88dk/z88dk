
; unsigned int stdc_bit_width_ul(unsigned long value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_bit_width_ul

EXTERN asm_stdc_bit_width_ul

defc stdc_bit_width_ul = asm_stdc_bit_width_ul

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_bit_width_ul
defc _stdc_bit_width_ul = stdc_bit_width_ul
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_bit_width_ul
defc ___stdc_bit_width_ul = stdc_bit_width_ul
ENDIF
