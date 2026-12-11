; ===============================================================
; C23 stdc_leading_ones: number of consecutive 1 bits from the most significant end
; ===============================================================
;
;   enter : dehl = value
;   exit  : hl = result
;   uses  : af, bc, de, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_leading_ones_ul

EXTERN asm_stdc_leading_zeros_ul

asm_stdc_leading_ones_ul:

   ld a,l
   cpl
   ld l,a
   ld a,h
   cpl
   ld h,a
   ld a,e
   cpl
   ld e,a
   ld a,d
   cpl
   ld d,a
   jp asm_stdc_leading_zeros_ul
