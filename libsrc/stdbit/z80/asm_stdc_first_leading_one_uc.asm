; ===============================================================
; C23 stdc_first_leading_one: 1 + the number of leading zeros, or 0 if there is no 1 bit
; ===============================================================
;
;   enter : l = value
;   exit  : hl = result
;   uses  : af, bc, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_first_leading_one_uc

EXTERN asm_stdc_leading_zeros_uc

asm_stdc_first_leading_one_uc:

   call asm_stdc_leading_zeros_uc

   ld a,l
   cp 8
   jr z,zero

   inc l
   ret

zero:

   ld l,0
   ret
