
; unsigned int stdc_first_trailing_zero_ull(unsigned long long value)  (fastcall)

IF !__CPU_INTEL__ && !__CPU_GBZ80__

SECTION code_clib
SECTION code_stdbit

PUBLIC stdc_first_trailing_zero_ull_fastcall

EXTERN asm_stdc_first_trailing_zero_ull, __i64_acc, l_load_64_dehldehl_mbc

stdc_first_trailing_zero_ull_fastcall:

   ld bc,__i64_acc
   call l_load_64_dehldehl_mbc

   jp asm_stdc_first_trailing_zero_ull

; SDCC bridge for Classic
IF __CLASSIC
PUBLIC _stdc_first_trailing_zero_ull_fastcall
defc _stdc_first_trailing_zero_ull_fastcall = stdc_first_trailing_zero_ull_fastcall
ENDIF


; Clang bridge for Classic
IF __CLASSIC
PUBLIC ___stdc_first_trailing_zero_ull_fastcall
defc ___stdc_first_trailing_zero_ull_fastcall = stdc_first_trailing_zero_ull_fastcall
ENDIF

ENDIF
