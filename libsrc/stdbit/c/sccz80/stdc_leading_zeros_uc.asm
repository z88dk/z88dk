
; unsigned int stdc_leading_zeros_uc(unsigned char value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_leading_zeros_uc

EXTERN asm_stdc_leading_zeros_uc

defc stdc_leading_zeros_uc = asm_stdc_leading_zeros_uc

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_leading_zeros_uc
defc _stdc_leading_zeros_uc = stdc_leading_zeros_uc
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_leading_zeros_uc
defc ___stdc_leading_zeros_uc = stdc_leading_zeros_uc
ENDIF
