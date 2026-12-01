; The backend for the PC-8801's colour planes, as a block of jps for
; tile_backend_install

    MODULE  pc88_tile_backend

    SECTION code_tile
    PUBLIC  __pc88_tile_backend

    EXTERN  __tile_draw_art_none
    EXTERN  __tile_glyph_none
    EXTERN  __pc88_tile_draw
    EXTERN  __pc88_tile_run
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_define
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget

; hl = table, de = first id, bc = n
pc88_art:
    ld      a,24
    jp      __tile_nat_art_table

pc88_caps:
    ld      hl,caps
    ret

    SECTION rodata_tile

__pc88_tile_backend:
    jp      __pc88_tile_draw
    jp      pc88_art
    jp      __tile_nat_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      pc88_caps
    jp      __pc88_tile_run
    jp      __tile_draw_art_none            ; draw_art
    jp      __tile_glyph_none               ; glyph

caps:
    defb    2                   ; level  = TILE_COLOUR
    defb    6                   ; format = TILE_FMT_PLANAR3
    defb    24                  ; three planes of 8 pixel rows
    defb    0
