; ===============================================================
; C23 stdc_bit_ceil: smallest power of two not less than the value (1 for 0 and 1)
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

PUBLIC asm_stdc_bit_ceil_ull

EXTERN asm_stdc_bit_width_ull

asm_stdc_bit_ceil_ull:

   ld a,h
   or e
   or d
   jr nz,big

   exx
   ld a,h
   or l
   or d
   or e
   exx
   jr nz,big

   ld a,l
   cp 2
   jr nc,big

   ld de,0
   ld hl,0
   exx
   ld de,0
   ld hl,0
   exx
   ld l,1
   ret

big:

   ld a,h
   or l
   dec hl
   jr nz,decdone

   ld a,d
   or e
   dec de
   jr nz,decdone

   exx
   ld a,h
   or l
   dec hl
   jr nz,back

   dec de

back:

   exx

decdone:

   call asm_stdc_bit_width_ull

   ld b,l
   ld de,0
   ld hl,0
   exx
   ld de,0
   ld hl,0
   exx
   ld l,1

loop:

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
   dec b
   jr nz,loop

   ret

ENDIF
