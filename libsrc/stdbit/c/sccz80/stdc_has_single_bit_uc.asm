
; _Bool stdc_has_single_bit_uc(unsigned char value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_has_single_bit_uc

EXTERN asm_stdc_has_single_bit_uc

defc stdc_has_single_bit_uc = asm_stdc_has_single_bit_uc

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_has_single_bit_uc
defc _stdc_has_single_bit_uc = stdc_has_single_bit_uc
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_has_single_bit_uc
defc ___stdc_has_single_bit_uc = stdc_has_single_bit_uc
ENDIF
