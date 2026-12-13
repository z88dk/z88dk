; ===============================================================
; C23 stdc_first_trailing_one: 1 + the number of trailing zeros, or 0 if there is no 1 bit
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

PUBLIC asm_stdc_first_trailing_one_ull

EXTERN asm_stdc_trailing_zeros_ull

asm_stdc_first_trailing_one_ull:

   call asm_stdc_trailing_zeros_ull

   ld a,l
   cp 64
   jr z,zero

   inc l
   ret

zero:

   ld l,0
   ret

ENDIF
