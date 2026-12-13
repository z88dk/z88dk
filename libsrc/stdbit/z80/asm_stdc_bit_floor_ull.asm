; ===============================================================
; C23 stdc_bit_floor: largest power of two not greater than the value (0 for 0)
; ===============================================================
;
;   enter : dehl'dehl = value
;   exit  : dehl'dehl = result
;   uses  : af, bc, de, hl, de', hl'
;
;   The alternate registers are used and left in the bank they were found in. The code relies on exx, so it
;   exists for the Z80 family only (the 8080, 8085, vm1 and gbz80 keep a 64-bit value in memory).
;
; ===============================================================

IF !__CPU_INTEL__ && !__CPU_GBZ80__

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_bit_floor_ull

EXTERN asm_stdc_bit_width_ull

asm_stdc_bit_floor_ull:

   call asm_stdc_bit_width_ull

   ld b,l
   ld de,0
   ld hl,0
   exx
   ld de,0
   ld hl,0
   exx
   ld a,b
   or a
   ret z

   ld l,1

loop:

   dec b
   ret z

   add hl,hl
   ex de,hl
   adc hl,hl
   ex de,hl
   exx
   adc hl,hl
   ex de,hl
   adc hl,hl
   ex de,hl
   exx
   jr loop

ENDIF
