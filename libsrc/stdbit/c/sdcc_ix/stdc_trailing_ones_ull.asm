
; unsigned int stdc_trailing_ones_ull(unsigned long long value)

IF !__CPU_INTEL__ && !__CPU_GBZ80__

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_trailing_ones_ull

EXTERN asm_stdc_trailing_ones_ull

_stdc_trailing_ones_ull:

   pop af
   pop hl
   pop de
   exx
   pop hl
   pop de
   push de
   push hl
   exx
   push de
   push hl
   push af

   jp asm_stdc_trailing_ones_ull

ENDIF
