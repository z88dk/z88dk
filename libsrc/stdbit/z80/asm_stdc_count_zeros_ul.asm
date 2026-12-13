; ===============================================================
; C23 stdc_count_zeros: number of 0 bits
; ===============================================================
;
;   enter : dehl = value
;   exit  : hl = result
;   uses  : af, bc, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_count_zeros_ul

EXTERN asm_stdc_count_ones_ul

asm_stdc_count_zeros_ul:

   call asm_stdc_count_ones_ul

   ld a,32
   sub l
   ld l,a
   ret
