
; _Bool stdc_has_single_bit_ul(unsigned long value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_has_single_bit_ul_fastcall

EXTERN asm_stdc_has_single_bit_ul

defc _stdc_has_single_bit_ul_fastcall = asm_stdc_has_single_bit_ul
