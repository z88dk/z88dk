; ===============================================================
; helper for stdc_count_ones: add the number of 1 bits of a byte to c
; ===============================================================
;
;   enter : a = byte, c = running total
;   exit  : c = c + number of 1 bits in a
;   uses  : af, b
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_popcnt8

asm_stdc_popcnt8:

   ld b,8

loop:

   rrca
   jr nc,next
   inc c

next:

   dec b
   jr nz,loop

   ret
