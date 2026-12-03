; void tile16_draw_art_attr(uint8_t x, uint8_t y, const void *art, uint8_t attr) __smallc
;
; tile16_draw_art for a backend whose cells have an attribute that is not part of the art (caps level TILE_ATTR1, format TILE_FMT_1BPP_ATTRS): the
; attribute is what the backend takes for the cell's colours. A backend without one ignores it.

    SECTION code_tile
    PUBLIC  tile16_draw_art_attr_callee
    PUBLIC  _tile16_draw_art_attr_callee

    EXTERN  asm_tile16_draw_art_attr

tile16_draw_art_attr_callee:
_tile16_draw_art_attr_callee:
    exx
    pop     hl                  ; hl' = the return address
    pop     de                  ; e' = attr
    exx
    pop     hl                  ; art
    pop     bc                  ; y (c)
    ld      b,c                 ; b = y
    pop     de                  ; x (e)
    ld      c,e                 ; c = x
    exx
    ld      a,e                 ; the attribute
    push    hl                  ; the return address again
    exx
    jp      asm_tile16_draw_art_attr
