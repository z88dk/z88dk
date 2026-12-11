
; unsigned int stdc_first_trailing_one_uc(unsigned char value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_first_trailing_one_uc

EXTERN asm_stdc_first_trailing_one_uc

defc stdc_first_trailing_one_uc = asm_stdc_first_trailing_one_uc

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_first_trailing_one_uc
defc _stdc_first_trailing_one_uc = stdc_first_trailing_one_uc
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_first_trailing_one_uc
defc ___stdc_first_trailing_one_uc = stdc_first_trailing_one_uc
ENDIF
