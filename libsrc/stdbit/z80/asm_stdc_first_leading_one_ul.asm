; ===============================================================
; C23 stdc_first_leading_one: 1 + the number of leading zeros, or 0 if there is no 1 bit
; ===============================================================
;
;   enter : dehl = value
;   exit  : hl = result
;   uses  : af, bc, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_first_leading_one_ul

EXTERN asm_stdc_leading_zeros_ul

asm_stdc_first_leading_one_ul:

   call asm_stdc_leading_zeros_ul

   ld a,l
   cp 32
   jr z,zero

   inc l
   ret

zero:

   ld l,0
   ret
