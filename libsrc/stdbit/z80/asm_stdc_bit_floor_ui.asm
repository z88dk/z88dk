; ===============================================================
; C23 stdc_bit_floor: largest power of two not greater than the value (0 for 0)
; ===============================================================
;
;   enter : hl = value
;   exit  : hl = result
;   uses  : af, bc, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_bit_floor_ui

EXTERN asm_stdc_bit_width_ui

asm_stdc_bit_floor_ui:

   call asm_stdc_bit_width_ui

   ld a,l
   ld hl,0
   or a
   ret z

   ld l,1

loop:

   dec a
   ret z

   add hl,hl
   jr loop
