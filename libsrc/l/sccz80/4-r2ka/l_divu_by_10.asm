; 80cc constant divide, selected by --opt-code-speed (Rabbit)
;
; unsigned 16-bit hl / 10 with one multiply. (n>>1) is under 32768, so the signed 16x16->32 `mul`
; is the unsigned product, and ((n>>1) * 0x6667) >> 17 equals n/10 for every 16-bit n, exactly.
;
; enter : hl = dividend
; exit  : hl = quotient, de = remainder
; uses  : af, de, hl (bc is saved and restored; ix, iy and the alternate registers are preserved)

SECTION code_clib
SECTION code_l_sccz80

PUBLIC l_divu_by_10

l_divu_by_10:
   ld a,l
   srl h
   rr l
   push bc
   ld bc,hl
   ld de,26215
   mul
   srl h
   rr l
   pop bc
   ld e,a
   ld a,l
   add a,a
   add a,a
   add a,l
   add a,a
   neg
   add a,e
   ld e,a
   ld d,0
   ret
