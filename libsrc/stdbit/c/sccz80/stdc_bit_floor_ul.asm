
; unsigned long stdc_bit_floor_ul(unsigned long value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_bit_floor_ul

EXTERN asm_stdc_bit_floor_ul

defc stdc_bit_floor_ul = asm_stdc_bit_floor_ul

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_bit_floor_ul
defc _stdc_bit_floor_ul = stdc_bit_floor_ul
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_bit_floor_ul
defc ___stdc_bit_floor_ul = stdc_bit_floor_ul
ENDIF
