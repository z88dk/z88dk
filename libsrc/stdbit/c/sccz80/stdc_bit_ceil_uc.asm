
; unsigned char stdc_bit_ceil_uc(unsigned char value)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_bit_ceil_uc

EXTERN asm_stdc_bit_ceil_uc

defc stdc_bit_ceil_uc = asm_stdc_bit_ceil_uc

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_bit_ceil_uc
defc _stdc_bit_ceil_uc = stdc_bit_ceil_uc
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_bit_ceil_uc
defc ___stdc_bit_ceil_uc = stdc_bit_ceil_uc
ENDIF
