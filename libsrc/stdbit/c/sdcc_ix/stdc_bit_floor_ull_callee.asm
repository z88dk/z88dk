
; unsigned long long stdc_bit_floor_ull(unsigned long long value)  (callee)

IF !__CPU_INTEL__ && !__CPU_GBZ80__

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_floor_ull_callee

EXTERN asm_stdc_bit_floor_ull, l_store_64_dehldehl_mbc

_stdc_bit_floor_ull_callee:

   pop af
   pop bc                      ; bc = result *
   pop hl
   pop de
   exx
   pop hl
   pop de
   exx
   push af

   push bc                     ; save result *
   call asm_stdc_bit_floor_ull
   pop bc
   jp l_store_64_dehldehl_mbc

ENDIF
