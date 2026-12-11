
; unsigned int stdc_bit_width_uc(unsigned char value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_width_uc_fastcall

EXTERN asm_stdc_bit_width_uc

defc _stdc_bit_width_uc_fastcall = asm_stdc_bit_width_uc
