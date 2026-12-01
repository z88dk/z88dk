; The backend for SAM mode 2, as a block of jps for tile_backend_install

    MODULE  sam_tile_mode2_backend

    SECTION code_tile
    PUBLIC  __sam_tile_mode2_backend

    EXTERN  __tile_draw_art_none
    EXTERN  __tile_glyph_none
    EXTERN  __sam_tile_mode2_draw
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_define
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget
    EXTERN  __tile_run_draw

; hl = table, c = first id, b = n
mode2_art:
    ld      a,16
    jp      __tile_nat_art_table

mode2_caps:
    ld      hl,caps
    ret

    SECTION rodata_tile

__sam_tile_mode2_backend:
    jp      __sam_tile_mode2_draw
    jp      mode2_art
    jp      __tile_nat_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      mode2_caps
    jp      __tile_run_draw
    jp      __tile_draw_art_none            ; draw_art
    jp      __tile_glyph_none               ; glyph

caps:
    defb    3                   ; level  = TILE_ATTR_ROWS
    defb    3                   ; format = TILE_FMT_1BPP_ROWATTR
    defb    16                  ; 8 pixel rows and 8 attribute bytes
    defb    0
