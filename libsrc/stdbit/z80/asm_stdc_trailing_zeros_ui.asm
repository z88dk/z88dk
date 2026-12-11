; ===============================================================
; C23 stdc_trailing_zeros: number of consecutive 0 bits from the least significant end
; ===============================================================
;
;   enter : hl = value
;   exit  : hl = result
;   uses  : af, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_trailing_zeros_ui

asm_stdc_trailing_zeros_ui:

   ld a,l
   or a
   jr nz,low

   ld a,h
   or a
   jr z,zero

   ld hl,8
   jr loop

low:

   ld hl,0

loop:

   rrca
   ret c
   inc l
   jr loop

zero:

   ld hl,16
   ret
