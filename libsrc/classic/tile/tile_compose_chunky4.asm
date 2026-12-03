; asm_tile_compose_chunky4: a 1 bit glyph in two colours as a TILE_FMT_CHUNKY4 tile
;
;   hl = the glyph: 8 bytes, bit 7 the left pixel
;   a  = the ink, b = the paper: palette indexes (0 to 15), as the nibble the backend wants
;   de = where the 32 bytes go: 8 pixel rows of 4 bytes, the left pixel in the high nibble
;
; A byte is two pixels, each the ink or the paper in its nibble: (mask and d) xor p, where p = the paper in both nibbles, d = ink xor paper
; in both, and mask is $F0 for a left pixel that is set and $0F for a right one. Destroys every register but ix. The two immediates are
; patched, so the routine has to be in RAM.

    SECTION code_tile
    PUBLIC  asm_tile_compose_chunky4

asm_tile_compose_chunky4:
    and     $0F
    ld      c,a
    add     a,a
    add     a,a
    add     a,a
    add     a,a
    or      c
    ld      c,a                 ; the ink in both nibbles
    ld      a,b
    and     $0F
    ld      b,a
    add     a,a
    add     a,a
    add     a,a
    add     a,a
    or      b                   ; the paper in both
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
    call    byte
    call    byte
    ex      af,af'
    dec     a
    jr      nz,row
    ret

; two pixels of the row in c (the left one first): their byte to (de)
byte:
    rlc     c
    sbc     a,a
    and     $F0
    ld      b,a
    rlc     c
    sbc     a,a
    and     $0F
    or      b
cc_d: and     0
cc_p: xor     0
    ld      (de),a
    inc     de
    ret
