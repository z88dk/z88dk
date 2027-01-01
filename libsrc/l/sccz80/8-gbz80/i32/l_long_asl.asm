;       Z88 Small C+ Run Time Library
;       Long support functions
;
;       djm 25/2/99
;       Made work! - Seems a little messed up previously (still untested)
;
;       aralbrec 01/2007
;       shifts are faster than doubling and ex with de/hl


SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_long_asl
PUBLIC  l_long_aslo


; Shift primary left by secondary
;
; Primary is on the stack, and is 32 bits long therefore we need only
; concern ourselves with l (secondary) as our counter

.l_long_asl
    pop     bc 
    ld      a,l         ; counter
    pop     hl
    pop     de
    push    bc

; Optimised version enters with dehl=long, count = a
.l_long_aslo
    ; A count of 32 or more is out of range. Masking it first makes 32 a no-op.
    cp      32
    jp      nc,wide
    and     31
    ret     Z

    ld      b,a
    ld      a,e         ;Primary = dahl

.loop
    add     hl,hl
    rla
    rl      d
    dec     b
    jp      NZ,loop

    ld      e,a
    ret

.wide
    ld      hl,0
    ld      de,0
    ret

