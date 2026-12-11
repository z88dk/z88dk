
; unsigned int stdc_trailing_zeros_uc(unsigned char value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_trailing_zeros_uc_fastcall

EXTERN asm_stdc_trailing_zeros_uc

defc _stdc_trailing_zeros_uc_fastcall = asm_stdc_trailing_zeros_uc
