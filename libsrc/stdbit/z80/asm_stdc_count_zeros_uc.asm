; ===============================================================
; C23 stdc_count_zeros: number of 0 bits
; ===============================================================
;
;   enter : l = value
;   exit  : hl = result
;   uses  : af, bc, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_count_zeros_uc

EXTERN asm_stdc_count_ones_uc

asm_stdc_count_zeros_uc:

   call asm_stdc_count_ones_uc

   ld a,8
   sub l
   ld l,a
   ret
