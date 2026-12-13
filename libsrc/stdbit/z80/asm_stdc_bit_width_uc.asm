; ===============================================================
; C23 stdc_bit_width: smallest number of bits that holds the value (0 for 0)
; ===============================================================
;
;   enter : l = value
;   exit  : hl = result
;   uses  : af, bc, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_bit_width_uc

EXTERN asm_stdc_leading_zeros_uc

asm_stdc_bit_width_uc:

   call asm_stdc_leading_zeros_uc

   ld a,8
   sub l
   ld l,a
   ret
