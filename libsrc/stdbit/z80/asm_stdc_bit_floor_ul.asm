; ===============================================================
; C23 stdc_bit_floor: largest power of two not greater than the value (0 for 0)
; ===============================================================
;
;   enter : dehl = value
;   exit  : dehl = result
;   uses  : af, b, de, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_bit_floor_ul

EXTERN asm_stdc_bit_width_ul

asm_stdc_bit_floor_ul:

   call asm_stdc_bit_width_ul

   ld b,l
   ld de,0
   ld hl,0
   ld a,b
   or a
   ret z

   ld l,1

loop:

   dec b
   ret z

   add hl,hl
   ld a,e
   rla
   ld e,a
   ld a,d
   rla
   ld d,a
   jr loop
