
; unsigned int stdc_first_trailing_zero_uc(unsigned char value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_first_trailing_zero_uc_fastcall

EXTERN asm_stdc_first_trailing_zero_uc

defc stdc_first_trailing_zero_uc_fastcall = asm_stdc_first_trailing_zero_uc

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_first_trailing_zero_uc_fastcall
defc _stdc_first_trailing_zero_uc_fastcall = stdc_first_trailing_zero_uc_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_first_trailing_zero_uc_fastcall
defc ___stdc_first_trailing_zero_uc_fastcall = stdc_first_trailing_zero_uc_fastcall
ENDIF
