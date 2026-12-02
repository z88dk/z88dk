; The backend for the PC-8001mkII's 320 x 200 mode, as a block of jps for tile_backend_install

    MODULE  pc8001_tile_backend

    SECTION code_tile
    PUBLIC  __pc8001_tile_backend

    EXTERN  __pc8001_tile_draw
    EXTERN  __pc8001_tile_draw_art
    EXTERN  __pc8001_tile_glyph
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_define
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget
    EXTERN  __tile_run_draw

; hl = table, de = first id, bc = n
pc8001_art:
    ld      a,16
    jp      __tile_nat_art_table

; The tile engine's row multiply for this backend's width: hl = b * 40 (the program gives the columns as 40: a rectangle of another width
; must not use this backend). Exported as asm_tile_rowmul, which is what the engine calls, so the generic routine (tile_rowmul.asm) is not
; linked. Keeps b and c.
pc8001_rowmul40:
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
    defc    asm_tile_rowmul = pc8001_rowmul40

    SECTION rodata_tile

__pc8001_tile_backend:
    jp      __pc8001_tile_draw
    jp      pc8001_art
    jp      __tile_nat_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      __tile_run_draw
    jp      __pc8001_tile_draw_art          ; draw_art
    jp      __pc8001_tile_glyph             ; glyph

caps:
    defb    2                   ; level  = TILE_COLOUR
    defb    9                   ; format = TILE_FMT_CHUNKY2
    defb    16                  ; 8 pixel rows of 2 bytes
    defb    0
