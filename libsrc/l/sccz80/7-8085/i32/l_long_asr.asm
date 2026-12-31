;       Z88 Small C+ Run Time Library
;       Long functions
;
;       feilipu 10/2021
;       8085 optimisation

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_long_asr
PUBLIC  l_long_asro

; Entry:    dehl = long
;           c = shift counter
.l_long_asro
    ld      a,c
    jp      entry

; Entry:    l = counter
;        sp + 2 = long to shift

.l_long_asr
    pop     bc
    ld      a,l
    pop     hl
    pop     de
    push    bc

.entry
    ; A count of 32 or more is out of range. Masking it first makes 32 a no-op.
    cp      32
    jp      nc,wide
    and     31
    ret     Z

    ld      b,a
    ex      de,hl

.loop
    sra     hl

    ld      a,d
    rra
    ld      d,a
    ld      a,e
    rra
    ld      e,a

    dec     b
    jp      NZ,loop
    ex      de,hl
    ret

.wide
    ld      a,d
    rla
    sbc     a,a
    ld      d,a
    ld      e,a
    ld      h,a
    ld      l,a
    ret
