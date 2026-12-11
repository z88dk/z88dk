; ===============================================================
; C23 stdc_bit_ceil: smallest power of two not less than the value (1 for 0 and 1)
; ===============================================================
;
;   enter : hl = value
;   exit  : hl = result
;   uses  : af, bc, de, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_bit_ceil_ui

EXTERN asm_stdc_bit_width_ui

asm_stdc_bit_ceil_ui:

   ld a,h
   or a
   jr nz,big

   ld a,l
   cp 2
   jr nc,big

   ld hl,1
   ret

big:

   dec hl
   call asm_stdc_bit_width_ui

   ld a,l
   ld hl,1

loop:

   add hl,hl
   dec a
   jr nz,loop

   ret
