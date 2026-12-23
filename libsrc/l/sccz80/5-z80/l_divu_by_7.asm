; 80cc constant divide, selected by --opt-code-speed
;
; unsigned 16-bit hl / 7, all 65536 dividends checked
;
; enter : hl = dividend
; exit  : hl = quotient, de = remainder, carry undefined
; uses  : af, de, hl (bc, ix, iy and the alternate registers are preserved)
;
; q = n/2 + n/16, q += q>>6, q += q>>12, q >>= 2 is at most 1 short of n/7 for every 16-bit n.
; The low bytes give n - 7q, 0..13, and one compare-and-subtract step finishes it.

SECTION code_clib
SECTION code_l_sccz80

PUBLIC l_divu_by_7

l_divu_by_7:
   ld a,l
   ld d,h
   ld e,l
   srl d
   rr e
   ld h,d
   ld l,e
   srl h
   rr l
   srl h
   rr l
   srl h
   rr l
   add hl,de
   ld d,h
   ld e,l
   srl d
   rr e
   srl d
   rr e
   srl d
   rr e
   srl d
   rr e
   srl d
   rr e
   srl d
   rr e
   add hl,de
   ld e,h
   ld d,0
   srl e
   srl e
   srl e
   srl e
   add hl,de
   srl h
   rr l
   srl h
   rr l
   ld e,a
   ld a,l
   add a,a
   add a,a
   add a,a
   sub l
   neg
   add a,e
   cp 7
IF __CPU_R4K__ | __CPU_R5K__
   jp c,done1
ELSE
   jr c,done1
ENDIF
   sub 7
   inc hl
done1:
   ld e,a
   ld d,0
   ret
