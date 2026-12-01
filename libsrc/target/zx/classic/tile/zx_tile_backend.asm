; The backend for the ZX screen layout (ZX Spectrum, SAM mode 1), as a block
; of jps for tile_backend_install

    MODULE  zx_tile_backend

    SECTION code_tile
    PUBLIC  __zx_tile_backend

    EXTERN  __tile_draw_art_none
    EXTERN  __tile_glyph_none
    EXTERN  __zx_tile_draw
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_define
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget
    EXTERN  __tile_run_draw

; hl = table, c = first id, b = n
zx_art:
    ld      a,9
    jp      __tile_nat_art_table

zx_caps:
    ld      hl,caps
    ret

    SECTION rodata_tile

__zx_tile_backend:
    jp      __zx_tile_draw
    jp      zx_art
    jp      __tile_nat_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      zx_caps
    jp      __tile_run_draw
    jp      __tile_draw_art_none            ; draw_art
    jp      __tile_glyph_none               ; glyph

caps:
    defb    1                   ; level  = TILE_ATTR1
    defb    2                   ; format = TILE_FMT_ZXCELL
    defb    9                   ; 8 pixel rows and an attribute byte
    defb    0
