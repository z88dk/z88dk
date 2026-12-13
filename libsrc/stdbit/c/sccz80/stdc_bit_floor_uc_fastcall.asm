
; unsigned char stdc_bit_floor_uc(unsigned char value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_bit_floor_uc_fastcall

EXTERN asm_stdc_bit_floor_uc

defc stdc_bit_floor_uc_fastcall = asm_stdc_bit_floor_uc

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_bit_floor_uc_fastcall
defc _stdc_bit_floor_uc_fastcall = stdc_bit_floor_uc_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_bit_floor_uc_fastcall
defc ___stdc_bit_floor_uc_fastcall = stdc_bit_floor_uc_fastcall
ENDIF
