; asm_tile16_draw_art, asm_tile16_draw_art_attr: tile_draw_art for a program that uses the 16 bit shadow (tile16_*), without the C wrapper and without the 8 bit
; shadow that asm_tile_draw_art keeps for tile_*
;
; Draw a tile from its art now, wherever the art is: the backend's draw_art slot, with the origin added. There is no id and no diff: the cell is drawn
; every time. If the cell is in the engine's rectangle its shadow is forgotten (0xFFFF, "unknown"), so a later tile16_put of the same id draws it again.
; A cell outside the rectangle (an icon above the map, say) is just drawn. x and y are from the origin as for the other calls, and wrap, so a row above the
; origin is a large y.
;
;   hl = art, c = x, b = y; asm_tile16_draw_art_attr also a = the attribute, for a backend whose cells have one (TILE_ATTR1, with the attribute apart from
;   the art), which reads it in a

    SECTION code_tile
    PUBLIC  asm_tile16_draw_art
    PUBLIC  asm_tile16_draw_art_attr

    EXTERN  asm_tile_rowmul
    EXTERN  __tile_vec
    EXTERN  __tile_ox
    EXTERN  __tile_oy
    EXTERN  __tile16_shadow
    EXTERN  __tile16_cols
    EXTERN  __tile16_rows

asm_tile16_draw_art:
    xor     a                   ; no attribute

asm_tile16_draw_art_attr:
    push    af                  ; the attribute
    push    hl
    push    bc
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
    pop     af                  ; the attribute
    jp      __tile_vec + 21

; hl = the index of cell (c = x, b = y) in a shadow of d columns and e rows, or carry set if it is outside it. Destroys a, b, de.
cell:
    ld      a,b
    cp      e
    jr      nc,outside
    ld      a,c
    cp      d
    jr      nc,outside
    ld      a,d                 ; the columns
    call    asm_tile_rowmul     ; hl = y * cols
    ld      e,c
    ld      d,0
    add     hl,de
    or      a                   ; (carry clear)
    ret
outside:
    scf
    ret
