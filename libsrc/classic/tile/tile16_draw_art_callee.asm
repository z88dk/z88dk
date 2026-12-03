; void tile16_draw_art(uint8_t x, uint8_t y, const void *art) __smallc
;
; tile_draw_art for the 16 bit shadow of tile16_init (tile16_draw_art.asm).

    SECTION code_tile
    PUBLIC  tile16_draw_art_callee
    PUBLIC  _tile16_draw_art_callee

    EXTERN  asm_tile16_draw_art

tile16_draw_art_callee:
_tile16_draw_art_callee:
    pop     af                  ; return address
    pop     hl                  ; art
    pop     de                  ; y (e)
    pop     bc                  ; x (c)
    push    af
    ld      b,e                 ; b = y, c = x
    jp      asm_tile16_draw_art
