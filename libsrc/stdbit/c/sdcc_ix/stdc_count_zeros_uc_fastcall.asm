
; unsigned int stdc_count_zeros_uc(unsigned char value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_count_zeros_uc_fastcall

EXTERN asm_stdc_count_zeros_uc

defc _stdc_count_zeros_uc_fastcall = asm_stdc_count_zeros_uc
