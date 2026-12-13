; ===============================================================
; C23 stdc_bit_ceil: smallest power of two not less than the value (1 for 0 and 1)
; ===============================================================
;
;   enter : l = value
;   exit  : hl = result (h = 0)
;   uses  : af, bc, de, hl
;
; ===============================================================

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_bit_ceil_uc

EXTERN asm_stdc_bit_width_uc

asm_stdc_bit_ceil_uc:

   ld a,l
   cp 2
   jr nc,big

   ld hl,1
   ret

big:

   dec l
   call asm_stdc_bit_width_uc

   ld a,l
   ld hl,1

loop:

   add hl,hl
   dec a
   jr nz,loop

   ld h,0
   ret
