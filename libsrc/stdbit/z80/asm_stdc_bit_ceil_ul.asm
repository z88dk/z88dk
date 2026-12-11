; ===============================================================
; C23 stdc_bit_ceil: smallest power of two not less than the value (1 for 0 and 1)
; ===============================================================
;
;   enter : dehl = value
;   exit  : dehl = result
;   uses  : af, bc, de, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_bit_ceil_ul

EXTERN asm_stdc_bit_width_ul

asm_stdc_bit_ceil_ul:

   ld a,d
   or e
   or h
   jr nz,big

   ld a,l
   cp 2
   jr nc,big

   ld hl,1
   ld de,0
   ret

big:

   ld a,h
   or l
   dec hl
   jr nz,skip

   dec de

skip:

   call asm_stdc_bit_width_ul

   ld b,l
   ld hl,1
   ld de,0

loop:

   add hl,hl
   ld a,e
   rla
   ld e,a
   ld a,d
   rla
   ld d,a
   dec b
   jr nz,loop

   ret
