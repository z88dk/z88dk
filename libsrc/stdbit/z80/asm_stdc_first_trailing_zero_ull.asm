; ===============================================================
; C23 stdc_first_trailing_zero: 1 + the number of trailing ones, or 0 if there is no 0 bit
; ===============================================================
;
;   enter : dehl'dehl = value
;   exit  : hl = result
;   uses  : af, bc, de, hl, de', hl'
;
;   The alternate registers are used and left in the bank they were found in. The code relies on exx, so it
;   exists for the Z80 family only (the 8080, 8085, vm1 and gbz80 keep a 64-bit value in memory).
;
; ===============================================================

IF !__CPU_INTEL__ && !__CPU_GBZ80__

SECTION code_clib
SECTION code_stdbit

PUBLIC asm_stdc_first_trailing_zero_ull

EXTERN asm_stdc_first_trailing_one_ull

asm_stdc_first_trailing_zero_ull:

   ld a,l
   cpl
   ld l,a
   ld a,h
   cpl
   ld h,a
   ld a,e
   cpl
   ld e,a
   ld a,d
   cpl
   ld d,a
   exx
   ld a,l
   cpl
   ld l,a
   ld a,h
   cpl
   ld h,a
   ld a,e
   cpl
   ld e,a
   ld a,d
   cpl
   ld d,a
   exx
   jp asm_stdc_first_trailing_one_ull

ENDIF
