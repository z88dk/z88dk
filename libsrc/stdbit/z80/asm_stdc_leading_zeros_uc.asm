; ===============================================================
; C23 stdc_leading_zeros: number of consecutive 0 bits from the most significant end
; ===============================================================
;
;   enter : l = value
;   exit  : hl = result
;   uses  : af, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_leading_zeros_uc

asm_stdc_leading_zeros_uc:

   ld a,l
   or a
   jr z,zero

   ld hl,0

loop:

   add a,a
   ret c
   inc l
   jr loop

zero:

   ld hl,8
   ret
