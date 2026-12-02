; Tile backend for the Samsung SPC-1500's 320 x 200 graphics mode (the 40 column
; CRTC mode): three 1 bit planes (blue, red, green: colour bits 0, 1, 2) of
; video RAM that is not in the Z80's memory but behind the I/O ports: OUT (C),A
; has the address in BC, the low byte in C and the high byte in B.
; A plane is 16 KB (blue at $4000, red at $8000, green at $C000); pixel row y of
; the character row r is at (y mod 8) * $800 + r * 40 + the
; column, so a cell (the byte at offset o = r * 40 + c) has its first line at
; $4000 + o in the blue plane and the next lines 8 on in the high
; byte; eight lines on is the first line of the next plane. A tile of
; TILE_FMT_PLANAR3 (the 8 pixel rows of blue, then of red, then of green;
; bit 7 the left pixel) therefore goes out in a row with the high byte only ever
; stepping by 8.
;
;   draw:     de = id, c = x, b = y
;   draw_art: hl = 24 bytes, c = x, b = y: any tile
;   glyph:    hl = 8 bytes of font, c = x, b = y, a = the attribute (ink in
;             bits 0-2, paper in bits 3-5, blue 1, red 2, green 4)
;
; The art is in the RAM (the table of tile_art_table). Interrupts are not
; stopped: a handler that does I/O has to keep BC.

    MODULE  spc1500_tile_draw

    SECTION code_tile
    PUBLIC  __spc1500_tile_draw
    PUBLIC  __spc1500_tile_draw_art
    PUBLIC  __spc1500_tile_glyph

    EXTERN  asm_tile_rowmul
    EXTERN  asm_tile_compose_planar3
    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n

__spc1500_tile_draw:
    ld      hl,(__tile_nat_first)
    ex      de,hl               ; hl = the id, de = the first registered
    or      a
    sbc     hl,de               ; hl = the index
    ret     c                   ; below the registered ids
    push    hl
    ld      de,(__tile_nat_n)
    sbc     hl,de               ; carry set when the index is below n
    pop     hl
    ret     nc                  ; not defined: draw nothing
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 8
    ld      d,h
    ld      e,l
    add     hl,hl
    add     hl,de               ; * 24
    ld      de,(__tile_nat_art)
    add     hl,de               ; hl = the tile

__spc1500_tile_draw_art:
    push    hl
    call    asm_tile_rowmul     ; hl = y * 40 (b, c kept)
    ld      e,c
    ld      d,0
    add     hl,de               ; the cell's offset
    ld      a,h
    or      $40                 ; the blue plane
    ld      b,a
    ld      c,l                 ; bc = the first line's address
    pop     hl
    call    plane8
    call    plane8
plane8:
    REPT    8
    ld      a,(hl)
    inc     hl
    out     (c),a
    ld      a,b
    add     a,8
    ld      b,a
    ENDR
    ret

; The character: made up as a tile in glyph_buf and drawn as any other art.
__spc1500_tile_glyph:
    push    bc                  ; x and y
    ld      de,glyph_buf
    call    asm_tile_compose_planar3
    pop     bc
    ld      hl,glyph_buf
    jp      __spc1500_tile_draw_art

glyph_buf:  defs    24          ; a character made up as three planes
