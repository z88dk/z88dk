; ===============================================================
; C23 stdc_first_trailing_zero: 1 + the number of trailing ones, or 0 if there is no 0 bit
; ===============================================================
;
;   enter : l = value
;   exit  : hl = result
;   uses  : af, bc, de, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_first_trailing_zero_uc

EXTERN asm_stdc_first_trailing_one_uc

asm_stdc_first_trailing_zero_uc:

   ld a,l
   cpl
   ld l,a
   jp asm_stdc_first_trailing_one_uc
