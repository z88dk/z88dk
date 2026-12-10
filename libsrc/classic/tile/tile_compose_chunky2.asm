; asm_tile_compose_chunky2: a 1 bit glyph in two colours as a TILE_FMT_CHUNKY2 tile
;
;   hl = the glyph: 8 bytes, bit 7 the left pixel
;   a  = the ink, b = the paper: pens 0 to 3
;   de = where the 16 bytes go: 8 pixel rows of 2 bytes, the left pixel in the top bits
;
; A byte is four pixels, each the ink or the paper in its two bits: (mask and d) xor p, where p = the paper in all four, d = ink xor paper
; in all four, and mask is 11 for each pixel that is set. Destroys every register but ix. The two immediates are patched, so the
; routine has to be in RAM.

    SECTION code_tile
    PUBLIC  asm_tile_compose_chunky2

asm_tile_compose_chunky2:
    and     3
    ld      c,a
    add     a,a
    add     a,a
    or      c
    ld      c,a
    add     a,a
    add     a,a
    add     a,a
    add     a,a
    or      c
    ld      c,a                 ; the ink in all four pixels
    ld      a,b
    and     3
    ld      b,a
    add     a,a
    add     a,a
    or      b
    ld      b,a
    add     a,a
    add     a,a
    add     a,a
    add     a,a
    or      b                   ; the paper in all four
    ld      (cc_p + 1),a
    xor     c
    ld      (cc_d + 1),a
    ld      a,8
row:
    ex      af,af'              ; (the row count is kept in af')
    ld      c,(hl)
    inc     hl
    call    byte
    call    byte
    ex      af,af'
    dec     a
    jr      nz,row
    ret

; four pixels of the row in c (the left one first): their byte to (de)
byte:
    rlc     c
    sbc     a,a
    and     $C0
    ld      b,a
    rlc     c
    sbc     a,a
    and     $30
    or      b
    ld      b,a
    rlc     c
    sbc     a,a
    and     $0C
    or      b
    ld      b,a
    rlc     c
    sbc     a,a
    and     $03
    or      b
cc_d: and     0
cc_p: xor     0
    ld      (de),a
    inc     de
    ret
