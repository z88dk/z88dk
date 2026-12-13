
; unsigned long long stdc_bit_floor_ull(unsigned long long value)  (fastcall)

IF !__CPU_INTEL__ && !__CPU_GBZ80__

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_bit_floor_ull_fastcall

EXTERN asm_stdc_bit_floor_ull, __i64_acc, l_load_64_dehldehl_mbc, l_store_64_dehldehl_mbc

stdc_bit_floor_ull_fastcall:

   ld hl,2
   add hl,sp
   ld c,(hl)
   inc hl
   ld b,(hl)                   ; bc = result *
   push bc

   ld bc,__i64_acc
   call l_load_64_dehldehl_mbc

   call asm_stdc_bit_floor_ull

   pop bc
   jp l_store_64_dehldehl_mbc

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_bit_floor_ull_fastcall
defc _stdc_bit_floor_ull_fastcall = stdc_bit_floor_ull_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_bit_floor_ull_fastcall
defc ___stdc_bit_floor_ull_fastcall = stdc_bit_floor_ull_fastcall
ENDIF

ENDIF
