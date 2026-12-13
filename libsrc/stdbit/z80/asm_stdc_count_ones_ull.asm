; ===============================================================
; C23 stdc_count_ones: number of 1 bits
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

PUBLIC asm_stdc_count_ones_ull

EXTERN asm_stdc_count_ones_ul

asm_stdc_count_ones_ull:

   call asm_stdc_count_ones_ul

   push hl
   exx
   call asm_stdc_count_ones_ul

   ld a,l
   exx
   pop hl
   add a,l
   ld l,a
   ld h,0
   ret

ENDIF
