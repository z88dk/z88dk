; ===============================================================
; C23 stdc_bit_floor: largest power of two not greater than the value (0 for 0)
; ===============================================================
;
;   enter : l = value
;   exit  : hl = result (h = 0)
;   uses  : af, bc, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_bit_floor_uc

EXTERN asm_stdc_bit_width_uc

asm_stdc_bit_floor_uc:

   call asm_stdc_bit_width_uc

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
