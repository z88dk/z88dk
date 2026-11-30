; void tile_draw_art(uint8_t x, uint8_t y, const void *art) __smallc
;
; Draw a tile from its art now, wherever the art is: the backend's draw_art slot,
; with the origin added. There is no id and no diff: the cell is drawn every
; time. If the cell is in the engine's rectangle its shadow is forgotten (255 or
; 0xFFFF, "unknown"), so a later tile_put or tile16_put of the same id draws it
; again. A cell outside the rectangle (an icon above the map, say) is just
; drawn. x and y are from the origin as for the other calls, and wrap, so a row
; above the origin is a large y.

    SECTION code_tile
    PUBLIC  tile_draw_art_callee
    PUBLIC  _tile_draw_art_callee
    PUBLIC  asm_tile_draw_art

    EXTERN  __tile_vec
    EXTERN  __tile_ox
    EXTERN  __tile_oy
    EXTERN  __tile_wide
    EXTERN  __tile_shadow
    EXTERN  __tile_cols
    EXTERN  __tile_rows
    EXTERN  __tile16_shadow
    EXTERN  __tile16_cols
    EXTERN  __tile16_rows

tile_draw_art_callee:
_tile_draw_art_callee:
    pop     af                  ; return address
    pop     hl                  ; art
    pop     de                  ; y (e)
    pop     bc                  ; x (c)
    push    af
    ld      b,e                 ; b = y, c = x

; hl = art, c = x, b = y
asm_tile_draw_art:
    push    hl
    push    bc
    ld      a,(__tile_wide)
    and     a
    jr      nz,wide
    ld      a,(__tile_cols)
    ld      d,a
    ld      a,(__tile_rows)
    ld      e,a
    call    cell
    jr      c,draw
    ld      de,(__tile_shadow)
    add     hl,de
    ld      (hl),255
    jr      draw
wide:
    ld      a,(__tile16_cols)
    ld      d,a
    ld      a,(__tile16_rows)
    ld      e,a
    call    cell
    jr      c,draw
    add     hl,hl               ; two bytes a cell
    ld      de,(__tile16_shadow)
    add     hl,de
    ld      (hl),255
    inc     hl
    ld      (hl),255
draw:
    pop     bc
    pop     hl
    ld      a,(__tile_ox)
    add     a,c
    ld      c,a
    ld      a,(__tile_oy)
    add     a,b
    ld      b,a
    jp      __tile_vec + 21

; hl = the index of cell (c = x, b = y) in a shadow of d columns and e rows, or
; carry set if it is outside it. Destroys a, b, de.
cell:
    ld      a,b
    cp      e
    jr      nc,outside
    ld      a,c
    cp      d
    jr      nc,outside
    ld      hl,0
    ld      a,b
    and     a
    jr      z,addx
    ld      e,d
    ld      d,0
rows:
    add     hl,de               ; + cols, y times
    djnz    rows
addx:
    ld      e,c
    ld      d,0
    add     hl,de
    or      a                   ; (carry clear)
    ret
outside:
    scf
    ret
