; 80cc constant divide, selected by --opt-code-speed
;
; signed 16-bit hl / 10: the unsigned routine on |hl|, then both results negated when hl was
; negative. That truncates toward zero and gives a remainder with the dividend's sign.
; -32768 works: |hl| is 0x8000 as an unsigned value.
;
; enter : hl = dividend
; exit  : hl = quotient, de = remainder
; uses  : af, de, hl (bc, ix, iy and the alternate registers are preserved)

SECTION code_clib
SECTION code_l_sccz80

PUBLIC l_divs_by_10

EXTERN l_divu_by_10

l_divs_by_10:
   bit 7,h
   jp z,l_divu_by_10
   xor a
   sub l
   ld l,a
   sbc a,a
   sub h
   ld h,a
   call l_divu_by_10
   xor a
   sub l
   ld l,a
   sbc a,a
   sub h
   ld h,a
   xor a
   sub e
   ld e,a
   sbc a,a
   sub d
   ld d,a
   ret
