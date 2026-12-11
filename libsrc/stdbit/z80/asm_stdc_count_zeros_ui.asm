; ===============================================================
; C23 stdc_count_zeros: number of 0 bits
; ===============================================================
;
;   enter : hl = value
;   exit  : hl = result
;   uses  : af, bc, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_count_zeros_ui

EXTERN asm_stdc_count_ones_ui

asm_stdc_count_zeros_ui:

   call asm_stdc_count_ones_ui

   ld a,16
   sub l
   ld l,a
   ret
