; The backend for the MZ-800's two colour planes, as a block of jps for
; tile_backend_install

    MODULE  mz800_tile_backend

    SECTION code_tile
    PUBLIC  __mz800_tile_backend

    EXTERN  __mz800_tile_draw_art
    EXTERN  __tile_glyph_none
    EXTERN  __mz800_tile_draw
    EXTERN  __mz800_tile_run
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_define
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget

; hl = table, de = first id, bc = n
mz800_art:
    ld      a,16
    jp      __tile_nat_art_table

mz800_caps:
    ld      hl,caps
    ret


; The tile engine's row multiply for this backend's width: hl = b * 40 (a = the columns, which the program gives as 40: a rectangle of another width
; must not use this backend). Exported as asm_tile_rowmul, which is what the engine calls, so the generic routine (tile_rowmul.asm) is not linked.
mz800_rowmul40:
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
    defc    asm_tile_rowmul = mz800_rowmul40

    SECTION rodata_tile

__mz800_tile_backend:
    jp      __mz800_tile_draw
    jp      mz800_art
    jp      __tile_nat_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      mz800_caps
    jp      __mz800_tile_run
    jp      __mz800_tile_draw_art           ; draw_art
    jp      __tile_glyph_none               ; glyph

caps:
    defb    2                   ; level  = TILE_COLOUR
    defb    7                   ; format = TILE_FMT_PLANAR2
    defb    16                  ; two planes of 8 pixel rows
    defb    2                   ; flags  = TILE_FLAG_LSB_LEFT: the left pixel is bit 0
