; ===============================================================
; C23 stdc_has_single_bit: 1 if exactly one bit is set, else 0
; ===============================================================
;
;   enter : dehl = value
;   exit  : hl = result
;   uses  : af, bc, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_has_single_bit_ul

EXTERN asm_stdc_count_ones_ul

asm_stdc_has_single_bit_ul:

   call asm_stdc_count_ones_ul

   ld a,l
   dec a
   ld hl,0
   ret nz

   inc l
   ret
