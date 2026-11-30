; The backend for the Multi 8's colour planes, as a block of jps for
; tile_backend_install

    MODULE  multi8_tile_backend

    SECTION code_tile
    PUBLIC  __multi8_tile_backend

    EXTERN  __multi8_tile_draw_art
    EXTERN  __multi8_tile_draw
    EXTERN  __multi8_tile_run
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_define
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget

; hl = table, de = first id, bc = n
multi8_art:
    ld      a,24
    jp      __tile_nat_art_table

multi8_caps:
    ld      hl,caps
    ret

    SECTION rodata_tile

__multi8_tile_backend:
    jp      __multi8_tile_draw
    jp      multi8_art
    jp      __tile_nat_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      multi8_caps
    jp      __multi8_tile_run
    jp      __multi8_tile_draw_art            ; draw_art

caps:
    defb    2                   ; level  = TILE_COLOUR
    defb    6                   ; format = TILE_FMT_PLANAR3
    defb    24                  ; three planes of 8 pixel rows
    defb    1                   ; flags  = TILE_FLAG_X2: each art pixel is shown twice across
