SECTION code_clib
SECTION code_l_x80cc

PUBLIC __x80_sdiv16_10

IF __CPU_INTEL__ | __CPU_GBZ80__
EXTERN l_div
ELSE
EXTERN l_divs_by_10
ENDIF

; 16-bit signed divide by ten for x80cc, mapped onto z88dk l_divs_by_10.
; 8080 family and gbz80 have no l_divs_by_10, so they divide by 10 with l_div.
;
; enter : hl = dividend
; exit  : hl = quotient, de = remainder
; uses  : af, de, hl (bc kept)

__x80_sdiv16_10:
IF __CPU_INTEL__ | __CPU_GBZ80__
   push bc
   ex de,hl
   ld hl,10
   call l_div
   pop bc
   ret
ELSE
   jp l_divs_by_10
ENDIF
