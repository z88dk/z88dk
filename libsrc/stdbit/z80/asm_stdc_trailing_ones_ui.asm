; ===============================================================
; C23 stdc_trailing_ones: number of consecutive 1 bits from the least significant end
; ===============================================================
;
;   enter : hl = value
;   exit  : hl = result
;   uses  : af, bc, de, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_trailing_ones_ui

EXTERN asm_stdc_trailing_zeros_ui

asm_stdc_trailing_ones_ui:

   ld a,l
   cpl
   ld l,a
   ld a,h
   cpl
   ld h,a
   jp asm_stdc_trailing_zeros_ui
