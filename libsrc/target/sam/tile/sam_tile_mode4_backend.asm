; The backend for SAM mode 4, as a block of jps for tile_backend_install

    MODULE  sam_tile_mode4_backend

    SECTION code_tile
    PUBLIC  __sam_tile_mode4_backend

    EXTERN  __tile_draw_art_none
    EXTERN  __tile_glyph_none
    EXTERN  __sam_tile_mode4_draw
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_define
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget
    EXTERN  __tile_run_draw

; hl = table, c = first id, b = n
mode4_art:
    ld      a,32
    jp      __tile_nat_art_table

mode4_caps:
    ld      hl,caps
    ret

    SECTION rodata_tile

__sam_tile_mode4_backend:
    jp      __sam_tile_mode4_draw
    jp      mode4_art
    jp      __tile_nat_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      mode4_caps
    jp      __tile_run_draw
    jp      __tile_draw_art_none            ; draw_art
    jp      __tile_glyph_none               ; glyph

caps:
    defb    2                   ; level  = TILE_COLOUR
    defb    4                   ; format = TILE_FMT_CHUNKY4
    defb    32                  ; 8 pixel rows of 4 bytes
    defb    0
