; ===============================================================
; C23 stdc_has_single_bit: 1 if exactly one bit is set, else 0
; ===============================================================
;
;   enter : hl = value
;   exit  : hl = result
;   uses  : af, bc, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_has_single_bit_ui

EXTERN asm_stdc_count_ones_ui

asm_stdc_has_single_bit_ui:

   call asm_stdc_count_ones_ui

   ld a,l
   dec a
   ld hl,0
   ret nz

   inc l
   ret
