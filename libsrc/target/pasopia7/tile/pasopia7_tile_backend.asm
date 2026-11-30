; The backend for the Pasopia 7's colour planes, as a block of jps for
; tile_backend_install

    MODULE  pasopia7_tile_backend

    SECTION code_tile
    PUBLIC  __pasopia7_tile_backend

    EXTERN  __pasopia7_tile_draw
    EXTERN  __pasopia7_tile_run
    EXTERN  __pasopia7_tile_draw_art
    EXTERN  __pasopia7_tile_define
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget

; hl = table, de = first id, bc = n
; hl = table, de = first id, bc = n: a table inside the window is the video RAM's (8 bytes a plane a tile), else the RAM's (24 bytes a tile)
pasopia7_art:
    ld      a,h
    sub     $80
    cp      $40
    ld      a,24
    jr      nc,ram_art
    ld      a,8
ram_art:
    jp      __tile_nat_art_table

pasopia7_caps:
    ld      hl,caps
    ret

    SECTION rodata_tile

__pasopia7_tile_backend:
    jp      __pasopia7_tile_draw
    jp      pasopia7_art
    jp      __pasopia7_tile_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      pasopia7_caps
    jp      __pasopia7_tile_run
    jp      __pasopia7_tile_draw_art        ; draw_art

caps:
    defb    2                   ; level  = TILE_COLOUR
    defb    6                   ; format = TILE_FMT_PLANAR3
    defb    24                  ; three planes of 8 pixel rows
    defb    4                   ; flags  = TILE_FLAG_VRAM_ART: a table in the window is in the video RAM
