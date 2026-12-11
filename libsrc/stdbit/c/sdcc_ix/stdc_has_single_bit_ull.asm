
; _Bool stdc_has_single_bit_ull(unsigned long long value)

IF !__CPU_INTEL__ && !__CPU_GBZ80__

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_has_single_bit_ull

EXTERN asm_stdc_has_single_bit_ull

_stdc_has_single_bit_ull:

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

   jp asm_stdc_has_single_bit_ull

ENDIF
