; ===============================================================
; C23 stdc_trailing_ones: number of consecutive 1 bits from the least significant end
; ===============================================================
;
;   enter : l = value
;   exit  : hl = result
;   uses  : af, bc, de, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_trailing_ones_uc

EXTERN asm_stdc_trailing_zeros_uc

asm_stdc_trailing_ones_uc:

   ld a,l
   cpl
   ld l,a
   jp asm_stdc_trailing_zeros_uc
