; The backend for the MZ-800's graphics mode with art of one bit a pixel and a pen byte a tile, as a block of jps for tile_backend_install: see
; mz800_tile_draw_1bpp.asm. The table of tile_art_table is 8 * n bytes of art and then n pen bytes; tile_define is not supported (the art is registered
; filled in). The 16 byte planar art of the other backend is mz800_tile_backend.asm.

    MODULE  mz800_tile_backend_1bpp

    SECTION code_tile
    PUBLIC  __mz800_tile_backend_1bpp

    EXTERN  __mz800_tile_draw_1bpp
    EXTERN  __mz800_tile_run_1bpp
    EXTERN  __mz800_tile_draw_art_1bpp
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget

; hl = table, de = first id, bc = n
mz800_art:
    ld      a,8
    jp      __tile_nat_art_table

mz800_caps:
    ld      hl,caps
    ret

mz800_nodefine:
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

__mz800_tile_backend_1bpp:
    jp      __mz800_tile_draw_1bpp
    jp      mz800_art
    jp      mz800_nodefine
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      mz800_caps
    jp      __mz800_tile_run_1bpp
    jp      __mz800_tile_draw_art_1bpp      ; draw_art
    jp      __mz800_tile_draw_art_1bpp      ; glyph: a character is 8 bytes of 1bpp art with the pens

caps:
    defb    1                   ; level  = TILE_ATTR1
    defb    8                   ; format = TILE_FMT_1BPP_ATTRS
    defb    8                   ; bytes of art a tile
    defb    0
