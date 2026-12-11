; ===============================================================
; C23 stdc_first_trailing_zero: 1 + the number of trailing ones, or 0 if there is no 0 bit
; ===============================================================
;
;   enter : dehl = value
;   exit  : hl = result
;   uses  : af, bc, de, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_first_trailing_zero_ul

EXTERN asm_stdc_first_trailing_one_ul

asm_stdc_first_trailing_zero_ul:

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
   jp asm_stdc_first_trailing_one_ul
