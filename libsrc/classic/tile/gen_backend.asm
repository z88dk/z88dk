; The generic console backend, as a block of jps for tile_backend_install

    SECTION rodata_tile
    PUBLIC  __tile_backend_generic

    EXTERN  __tile_draw_art_none
    EXTERN  __tile_glyph_none
    EXTERN  __tile_gen_draw
    EXTERN  __tile_gen_art_table
    EXTERN  __tile_gen_defineset
    EXTERN  __tile_gen_flush
    EXTERN  __tile_gen_forget
    EXTERN  __tile_gen_getcaps
    EXTERN  __tile_run_draw

__tile_backend_generic:
    jp      __tile_gen_draw
    jp      __tile_gen_art_table
    jp      __tile_gen_defineset
    jp      __tile_gen_flush
    jp      __tile_gen_forget
    jp      __tile_gen_getcaps
    jp      __tile_run_draw
    jp      __tile_draw_art_none            ; draw_art
    jp      __tile_glyph_none               ; glyph
