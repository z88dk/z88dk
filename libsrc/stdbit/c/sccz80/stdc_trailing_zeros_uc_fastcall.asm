
; unsigned int stdc_trailing_zeros_uc(unsigned char value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_trailing_zeros_uc_fastcall

EXTERN asm_stdc_trailing_zeros_uc

defc stdc_trailing_zeros_uc_fastcall = asm_stdc_trailing_zeros_uc

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_trailing_zeros_uc_fastcall
defc _stdc_trailing_zeros_uc_fastcall = stdc_trailing_zeros_uc_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_trailing_zeros_uc_fastcall
defc ___stdc_trailing_zeros_uc_fastcall = stdc_trailing_zeros_uc_fastcall
ENDIF
