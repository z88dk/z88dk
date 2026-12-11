
; unsigned long long stdc_bit_floor_ull(unsigned long long value)

IF !__CPU_INTEL__ && !__CPU_GBZ80__

SECTION code_clib
SECTION code_stdbit

PUBLIC _stdc_bit_floor_ull

EXTERN asm_stdc_bit_floor_ull, l_store_64_dehldehl_mbc

_stdc_bit_floor_ull:

   pop af
   pop bc                      ; bc = result *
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
   push bc
   push af

   push bc                     ; save result *
   call asm_stdc_bit_floor_ull
   pop bc
   jp l_store_64_dehldehl_mbc

ENDIF
