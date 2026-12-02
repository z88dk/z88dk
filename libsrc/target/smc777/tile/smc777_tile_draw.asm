; Tile backend for the SMC-777's 320 x 200 graphics mode: 4 bits a pixel (the left pixel in the high nibble), 160 bytes a pixel row, so a
; cell is 8 x 8 pixels, 4 bytes wide, and 8 of the cells are a character row; the tile engine's tiles are TILE_FMT_CHUNKY4, 32 bytes.
;
; The 32 KB of graphics RAM is not in the Z80's memory but behind the I/O ports: OUT (C),A has the address's high byte (bits 8 to 14) in C,
; with bit 7 set, and the low byte in B. Pixel row y of the character row r is at y * $1000 + r * 160 + the byte in the row, so a cell's
; first line is at r * 160 + c * 4 and the next lines are $1000 on.
;
; OUTD decrements B before the access: a cell is written backwards, from the last byte of the last line, so the art is read in the order it
; is kept (the last byte of the tile first, B = the line's address + 3 for it, and the 8 lines in descending order).
;
;   draw:     de = id, c = x, b = y
;   draw_art: hl = 32 bytes, c = x, b = y: any tile
;   glyph:    hl = 8 bytes of font, c = x, b = y, a = the attribute (ink in bits 0-2, paper in bits 3-5, blue 1, red 2, green 4)
;
; The art is in the RAM (the table of tile_art_table), and the machine's colour in a nibble is blue 1, green 2, red 4, so the art is in
; those: a glyph's colours are turned from the attribute's (red and green change places).

    MODULE  smc777_tile_draw

    SECTION code_tile
    PUBLIC  __smc777_tile_draw
    PUBLIC  __smc777_tile_draw_art
    PUBLIC  __smc777_tile_glyph

    EXTERN  asm_tile_rowmul
    EXTERN  asm_tile_compose_chunky4
    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n

__smc777_tile_draw:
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
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 32
    ld      de,(__tile_nat_art)
    add     hl,de               ; hl = the tile

__smc777_tile_draw_art:
    push    hl
    call    asm_tile_rowmul     ; hl = y * 40 (b, c kept)
    ld      e,c
    ld      d,0
    add     hl,de
    add     hl,hl
    add     hl,hl               ; * 4: the cell's offset
    ex      de,hl
    pop     hl
    ld      bc,31
    add     hl,bc               ; the last byte of the last line
    ld      a,d
    or      $F0                 ; the port: bit 7, the line 7 ($7000), and the offset's high byte (under $1000)
    ld      c,a
    ld      a,e
    add     a,4
    ld      e,a                 ; the line's B: its address + 4, as OUTD decrements first
    ld      b,a
    REPT    8
    outd
    outd
    outd
    outd
    ld      b,e
    ld      a,c
    sub     $10
    ld      c,a
    ENDR
    ret

; The character: made up as a tile in glyph_buf and drawn as any other art.
__smc777_tile_glyph:
    push    bc                  ; x and y
    push    hl                  ; the glyph
    ld      c,a
    rrca
    rrca
    rrca
    and     7
    call    colour
    ld      b,a                 ; the paper
    ld      a,c
    and     7
    call    colour              ; the ink
    pop     hl
    ld      de,glyph_buf
    call    asm_tile_compose_chunky4
    pop     bc
    ld      hl,glyph_buf
    jp      __smc777_tile_draw_art

; a = a colour (0 to 7, red 2 and green 4): a = the machine's nibble for it (red 4 and green 2). Uses hl, de.
colour:
    ld      hl,hw_colour
    ld      e,a
    ld      d,0
    add     hl,de
    ld      a,(hl)
    ret

hw_colour:
    defb    0, 1, 4, 5, 2, 3, 6, 7

glyph_buf:  defs    32          ; a character made up as a tile (in the code: low RAM, as the other backends keep their variables)
