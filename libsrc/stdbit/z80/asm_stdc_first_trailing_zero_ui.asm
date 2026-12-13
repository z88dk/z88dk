; ===============================================================
; C23 stdc_first_trailing_zero: 1 + the number of trailing ones, or 0 if there is no 0 bit
; ===============================================================
;
;   enter : hl = value
;   exit  : hl = result
;   uses  : af, bc, de, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_first_trailing_zero_ui

EXTERN asm_stdc_first_trailing_one_ui

asm_stdc_first_trailing_zero_ui:

   ld a,l
   cpl
   ld l,a
   ld a,h
   cpl
   ld h,a
   jp asm_stdc_first_trailing_one_ui
