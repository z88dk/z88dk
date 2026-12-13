
; unsigned int stdc_first_trailing_zero_uc(unsigned char value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_first_trailing_zero_uc_fastcall

EXTERN asm_stdc_first_trailing_zero_uc

defc _stdc_first_trailing_zero_uc_fastcall = asm_stdc_first_trailing_zero_uc
