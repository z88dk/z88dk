
; unsigned int stdc_trailing_zeros_ull(unsigned long long value)  (callee)

IF !__CPU_INTEL__ && !__CPU_GBZ80__

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_trailing_zeros_ull_callee

EXTERN asm_stdc_trailing_zeros_ull

_stdc_trailing_zeros_ull_callee:

   pop af
   pop hl
   pop de
   exx
   pop hl
   pop de
   exx
   push af

   jp asm_stdc_trailing_zeros_ull

ENDIF
