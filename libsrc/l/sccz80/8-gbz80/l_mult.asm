SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_mult
PUBLIC  l_mult_u
PUBLIC  l_mult_0

; Multiply two 16 bit numbers hl=bc*de ((un)signed)
.l_mult_0
        ld      hl,bc
; Multiply two 16 bit numbers hl=hl*de (signed)
.l_mult
; Multiply two 16 bit numbers hl=hl*de (unsigned)
.l_mult_u
        inc     h
        dec     h
        jr      z,eight_bit
        ld      a,d
        or      a
        jr      z,swap
        ld      a,h
        ld      c,l
        ld      b,16
        ld      hl,0

.l_mult1
        add     hl,hl
        rl      c
        rla                     ;DLE 27/11/98
        jr      NC,l_mult2
        add     hl,de
.l_mult2
        djnz    l_mult1
        ret

; D == 0 and H is not: DE is the 8-bit multiplier, so swap. H is not read below.
swap:
        ld      a,l
        ld      l,e
        ld      e,a
        ld      d,h

; H == 0: the multiplier fits in L. Shift it right one bit at a time so the
; loop stops once the remaining multiplier is zero (leading zeros cost nothing),
; while the multiplicand DE doubles each trip.
eight_bit:
        ld      c,l
        ld      hl,0
loop8:
        srl     c               ; C bit 0 -> carry
        jr      NC,noadd
        add     hl,de
noadd:
        ld      a,c
        or      a
        ret     z
        sla     e
        rl      d
        jr      loop8
