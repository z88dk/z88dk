; ===============================================================
; C23 stdc_bit_width: smallest number of bits that holds the value (0 for 0)
; ===============================================================
;
;   enter : dehl = value
;   exit  : hl = result
;   uses  : af, bc, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_bit_width_ul

EXTERN asm_stdc_leading_zeros_ul

asm_stdc_bit_width_ul:

   call asm_stdc_leading_zeros_ul

   ld a,32
   sub l
   ld l,a
   ret
