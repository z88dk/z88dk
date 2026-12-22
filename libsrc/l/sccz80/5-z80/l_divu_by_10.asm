; 80cc constant divide, selected by --opt-code-speed
;
; unsigned 16-bit hl / 10, all 65536 dividends checked
;
; enter : hl = dividend
; exit  : hl = quotient, de = remainder, carry undefined
; uses  : af, de, hl (bc, ix, iy and the alternate registers are preserved)
;
; q = n/2 + n/4, q += q>>4, q += q>>8, q >>= 3 is at most 1 short of n/10 for every 16-bit n.
; The low bytes give n - 10q, 0..19, and one compare-and-subtract step finishes it.

SECTION code_clib
SECTION code_l_sccz80

PUBLIC l_divu_by_10

l_divu_by_10:
   ld a,l
   ld d,h
   ld e,l
   srl d
   rr e
   ld h,d
   ld l,e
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
   add hl,de
   ld e,h
   ld d,0
   add hl,de
   srl h
   rr l
   srl h
   rr l
   srl h
   rr l
   ld e,a
   ld a,l
   add a,a
   add a,a
   add a,l
   add a,a
   neg
   add a,e
   cp 10
IF __CPU_R4K__ | __CPU_R5K__
   jp c,done1
ELSE
   jr c,done1
ENDIF
   sub 10
   inc hl
done1:
   ld e,a
   ld d,0
   ret
