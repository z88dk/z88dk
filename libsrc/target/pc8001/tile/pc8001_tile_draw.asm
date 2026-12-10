; Tile draw for the PC-8001mkII's 320 x 200 mode: one plane of 2 bits a pixel (the pen 0 to 3, the left pixel in the top bits), 80 bytes a
; pixel row, paged over $8000-$BFFF by writing port $5C (and $5F to get the RAM back). A cell is 8 x 8 pixels, 2 bytes wide, at
; $8000 + y * 640 + x * 2 with its rows 80 bytes apart; the tile engine's tiles are TILE_FMT_CHUNKY2, 16 bytes.
;
; While the plane is in, the RAM at $8000 and above is out, so the tile is copied to cell_buf first and written from there: the buffer and
; the routine that pages are in code_driver, which is low in memory. The art can be anywhere.
; Interrupts are off for the write.
;
;   draw:     de = id, c = x, b = y
;   draw_art: hl = 16 bytes, c = x, b = y: any tile
;   glyph:    hl = 8 bytes of font, c = x, b = y, a = the attribute (the ink pen in bits 0-1, the paper pen in bits 2-3)

    MODULE  pc8001_tile_draw

    SECTION code_tile
    PUBLIC  __pc8001_tile_draw
    PUBLIC  __pc8001_tile_draw_art
    PUBLIC  __pc8001_tile_glyph

    EXTERN  asm_tile_rowmul
    EXTERN  asm_tile_compose_chunky2
    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  l_push_di
    EXTERN  l_pop_ei

__pc8001_tile_draw:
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
    add     hl,hl               ; * 16
    ld      de,(__tile_nat_art)
    add     hl,de               ; hl = the tile

__pc8001_tile_draw_art:
    ld      de,cell_buf
    push    bc
    ld      bc,16
    ldir
    pop     bc
    jr      put

; The character: made up as a tile in cell_buf.
__pc8001_tile_glyph:
    push    bc                  ; x and y
    ld      c,a
    rrca
    rrca
    and     3
    ld      b,a                 ; the paper
    ld      a,c
    and     3                   ; the ink
    ld      de,cell_buf
    call    asm_tile_compose_chunky2
    pop     bc

; cell_buf to the cell at c = x, b = y
put:
    call    l_push_di
    call    asm_tile_rowmul     ; hl = y * 40 (b, c kept)
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; y * 640
    ld      e,c
    ld      d,0
    add     hl,de
    add     hl,de               ; + x * 2
    set     7,h                 ; + $8000
    call    __pc8001_cell_write
    call    l_pop_ei
    ret

    SECTION code_driver
    PUBLIC  __pc8001_cell_write

; hl = the cell's address on the screen: cell_buf to the cell
__pc8001_cell_write:
    ld      de,cell_buf
    ld      bc,79
    out     ($5c),a
    REPT    7
    ld      a,(de)
    ld      (hl),a
    inc     de
    inc     hl
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ENDR
    ld      a,(de)
    ld      (hl),a
    inc     de
    inc     hl
    ld      a,(de)
    ld      (hl),a
    out     ($5f),a
    ret

cell_buf:
    defs    16
