
; unsigned int stdc_leading_ones_uc(unsigned char value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_leading_ones_uc_fastcall

EXTERN asm_stdc_leading_ones_uc

defc _stdc_leading_ones_uc_fastcall = asm_stdc_leading_ones_uc
