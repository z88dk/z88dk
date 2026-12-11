
; _Bool stdc_has_single_bit_ui(unsigned int value)  (fastcall)

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_has_single_bit_ui_fastcall

EXTERN asm_stdc_has_single_bit_ui

defc stdc_has_single_bit_ui_fastcall = asm_stdc_has_single_bit_ui

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_has_single_bit_ui_fastcall
defc _stdc_has_single_bit_ui_fastcall = stdc_has_single_bit_ui_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_has_single_bit_ui_fastcall
defc ___stdc_has_single_bit_ui_fastcall = stdc_has_single_bit_ui_fastcall
ENDIF
