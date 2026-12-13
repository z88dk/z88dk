; ===============================================================
; C23 stdc_count_ones: number of 1 bits
; ===============================================================
;
;   enter : hl = value
;   exit  : hl = result
;   uses  : af, bc, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_count_ones_ui

EXTERN asm_stdc_popcnt8

asm_stdc_count_ones_ui:

   ld c,0
   ld a,l
   call asm_stdc_popcnt8
   ld a,h
   call asm_stdc_popcnt8
   ld l,c
   ld h,0
   ret
