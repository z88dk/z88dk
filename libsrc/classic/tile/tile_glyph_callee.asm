; void tile_glyph(uint8_t x, uint8_t y, uint8_t ch, uint8_t attr) __smallc
;
; Draw a character from the font (tile_glyph_font), as the backend does it best: its glyph slot. x and y are the screen's cells, not the engine's
; rectangle's: the origin is not added and the shadow is not touched (a character is not a tile of the map; a program that draws one over the map
; forgets those cells itself, as tile_invalidate does for all of them). attr is as tile_draw_art_attr's: ink in bits 0-2, paper in bits 3-5
; for a backend with colour cells; a backend that has no attribute draws the glyph in its own way.

    SECTION code_tile
    PUBLIC  tile_glyph_callee
    PUBLIC  _tile_glyph_callee

    PUBLIC  asm_tile_glyph
    EXTERN  __tile_vec
    EXTERN  __tile_glyphs

tile_glyph_callee:
_tile_glyph_callee:
    exx
    pop     hl                  ; hl' = the return address
    pop     de                  ; e' = attr
    exx
    pop     hl                  ; ch (l)
    pop     bc                  ; y (c)
    pop     de                  ; x (e)
    ld      b,c                 ; b = y
    ld      c,e                 ; c = x
    ld      h,0
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; ch * 8
    ld      de,(__tile_glyphs)
    add     hl,de               ; the glyph
    exx
    ld      a,e                 ; the attribute
    push    hl                  ; the return address again
    exx

; hl = the glyph (8 bytes), c = x, b = y, a = the attribute
asm_tile_glyph:
    jp      __tile_vec + 24
