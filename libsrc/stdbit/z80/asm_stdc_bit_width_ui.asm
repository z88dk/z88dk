; ===============================================================
; C23 stdc_bit_width: smallest number of bits that holds the value (0 for 0)
; ===============================================================
;
;   enter : hl = value
;   exit  : hl = result
;   uses  : af, bc, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_bit_width_ui

EXTERN asm_stdc_leading_zeros_ui

asm_stdc_bit_width_ui:

   call asm_stdc_leading_zeros_ui

   ld a,16
   sub l
   ld l,a
   ret
