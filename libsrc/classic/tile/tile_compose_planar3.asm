; asm_tile_compose_planar3: a 1 bit glyph in colours as the three planes of a TILE_FMT_PLANAR3 tile
;
;   hl = the glyph: 8 bytes, bit 7 the left pixel
;   a  = the attribute: ink in bits 0-2, paper in bits 3-5 (blue 1, red 2, green 4)
;   de = where the 24 bytes go: blue, red and green planes of 8 bytes
;
; A plane is its glyph with the ink and the paper of that plane's colour bit set: ((g xor x) and m) or o, where x = paper and not ink,
; m = ink xor paper, o = ink and paper. Destroys every register but ix. The three immediates are patched, so the routine has to be in RAM.

    SECTION code_tile
    PUBLIC  asm_tile_compose_planar3

asm_tile_compose_planar3:
    ld      (attr),a
    ld      b,3
plane:
    push    bc
    push    hl
    ld      a,(attr)
    ld      b,a
    and     1
    neg
    ld      c,a                 ; the ink: all ones if it is set in this plane
    ld      a,b
    rrca
    rrca
    rrca
    and     1
    neg
    ld      b,a                 ; the paper
    ld      a,c
    cpl
    and     b
    ld      (cx_x + 1),a
    ld      a,c
    xor     b
    ld      (cx_m + 1),a
    ld      a,c
    and     b
    ld      (cx_o + 1),a
    ld      a,(attr)
    rrca                        ; the next plane's colour bits
    ld      (attr),a
    ld      b,8
row:
    ld      a,(hl)
    inc     hl
cx_x: xor     0
cx_m: and     0
cx_o: or      0
    ld      (de),a
    inc     de
    djnz    row
    pop     hl
    pop     bc
    djnz    plane
    ret

attr:   defb    0
