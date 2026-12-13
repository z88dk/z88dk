
; _Bool stdc_has_single_bit_uc(unsigned char value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_has_single_bit_uc_fastcall

EXTERN asm_stdc_has_single_bit_uc

defc _stdc_has_single_bit_uc_fastcall = asm_stdc_has_single_bit_uc
