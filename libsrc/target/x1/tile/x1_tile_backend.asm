; The backend for the X1's 320 x 200 mode, as a block of jps for tile_backend_install

    MODULE  x1_tile_backend

    SECTION code_tile
    PUBLIC  __x1_tile_backend

    EXTERN  __x1_tile_draw
    EXTERN  __x1_tile_draw_art
    EXTERN  __x1_tile_glyph
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_define
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget
    EXTERN  __tile_run_draw

; hl = table, de = first id, bc = n
x1_art:
    ld      a,24
    jp      __tile_nat_art_table

x1_caps:
    ld      hl,caps
    ret

; The tile engine's row multiply for this backend's width: hl = b * 40 (the program gives the columns as 40: a rectangle of another width
; must not use this backend). Exported as asm_tile_rowmul, which is what the engine calls, so the generic routine (tile_rowmul.asm) is not
; linked. Keeps b and c.
x1_rowmul40:
    ld      l,b
    ld      h,0
    ld      d,h
    ld      e,l
    add     hl,hl
    add     hl,hl
    add     hl,de               ; y * 5
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 8
    ret

    PUBLIC  asm_tile_rowmul
    defc    asm_tile_rowmul = x1_rowmul40

    SECTION rodata_tile

__x1_tile_backend:
    jp      __x1_tile_draw
    jp      x1_art
    jp      __tile_nat_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      x1_caps
    jp      __tile_run_draw
    jp      __x1_tile_draw_art              ; draw_art
    jp      __x1_tile_glyph                 ; glyph

caps:
    defb    2                   ; level  = TILE_COLOUR
    defb    6                   ; format = TILE_FMT_PLANAR3
    defb    24                  ; three planes of 8 pixel rows
    defb    0
