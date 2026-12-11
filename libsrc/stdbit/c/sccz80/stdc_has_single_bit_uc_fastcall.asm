
; _Bool stdc_has_single_bit_uc(unsigned char value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_has_single_bit_uc_fastcall

EXTERN asm_stdc_has_single_bit_uc

defc stdc_has_single_bit_uc_fastcall = asm_stdc_has_single_bit_uc

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_has_single_bit_uc_fastcall
defc _stdc_has_single_bit_uc_fastcall = stdc_has_single_bit_uc_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_has_single_bit_uc_fastcall
defc ___stdc_has_single_bit_uc_fastcall = stdc_has_single_bit_uc_fastcall
ENDIF
