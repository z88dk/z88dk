; ===============================================================
; C23 stdc_has_single_bit: 1 if exactly one bit is set, else 0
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

PUBLIC asm_stdc_has_single_bit_ull

EXTERN asm_stdc_count_ones_ull

asm_stdc_has_single_bit_ull:

   call asm_stdc_count_ones_ull

   ld a,l
   dec a
   ld hl,0
   ret nz

   inc l
   ret

ENDIF
