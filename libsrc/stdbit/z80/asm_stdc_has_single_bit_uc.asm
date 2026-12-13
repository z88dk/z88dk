; ===============================================================
; C23 stdc_has_single_bit: 1 if exactly one bit is set, else 0
; ===============================================================
;
;   enter : l = value
;   exit  : hl = result
;   uses  : af, bc, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_has_single_bit_uc

EXTERN asm_stdc_count_ones_uc

asm_stdc_has_single_bit_uc:

   call asm_stdc_count_ones_uc

   ld a,l
   dec a
   ld hl,0
   ret nz

   inc l
   ret
