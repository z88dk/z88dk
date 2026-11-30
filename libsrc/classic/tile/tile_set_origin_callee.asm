; void tile_set_origin(uint8_t x, uint8_t y)
;
; Put the engine's top left cell at (x, y) on the screen. Every cell the engine
; draws is moved by it, whatever the backend, and the shadow and the engine's
; own coordinates stay as they are. The screen is forgotten, so the next draw
; repaints at the new place (what was drawn at the old one is not erased).
; tile_init and tile16_init put the origin back at (0, 0).

    SECTION code_clib
    PUBLIC  tile_set_origin_callee
    PUBLIC  _tile_set_origin_callee
    PUBLIC  asm_tile_set_origin

    EXTERN  __tile_ox
    EXTERN  __tile_oy
    EXTERN  asm_tile_invalidate
    EXTERN  asm_tile16_invalidate

tile_set_origin_callee:
_tile_set_origin_callee:
    pop     hl                  ; return address
    pop     de                  ; y (e)
    pop     bc                  ; x (c)
    push    hl

; enter: c = x, e = y
asm_tile_set_origin:
    ld      a,c
    ld      (__tile_ox),a
    ld      a,e
    ld      (__tile_oy),a
    call    asm_tile_invalidate     ; whichever front end is in use: the other has no cells
    jp      asm_tile16_invalidate
