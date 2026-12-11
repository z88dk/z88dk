; ===============================================================
; C23 stdc_trailing_zeros: number of consecutive 0 bits from the least significant end
; ===============================================================
;
;   enter : dehl = value
;   exit  : hl = result
;   uses  : af, c, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_trailing_zeros_ul

asm_stdc_trailing_zeros_ul:

   ld c,0
   ld a,l
   or a
   jr nz,found

   ld c,8
   ld a,h
   or a
   jr nz,found

   ld c,16
   ld a,e
   or a
   jr nz,found

   ld c,24
   ld a,d
   or a
   jr z,zero

found:

   ld l,c
   ld h,0

loop:

   rrca
   ret c
   inc l
   jr loop

zero:

   ld hl,32
   ret
