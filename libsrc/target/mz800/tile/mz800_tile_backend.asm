; The backend for the MZ-800's two colour planes, as a block of jps for
; tile_backend_install

    MODULE  mz800_tile_backend

    SECTION code_tile
    PUBLIC  __mz800_tile_backend

    EXTERN  __tile_draw_art_none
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

    SECTION rodata_tile

__mz800_tile_backend:
    jp      __mz800_tile_draw
    jp      mz800_art
    jp      __tile_nat_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      mz800_caps
    jp      __mz800_tile_run
    jp      __tile_draw_art_none            ; draw_art

caps:
    defb    2                   ; level  = TILE_COLOUR
    defb    7                   ; format = TILE_FMT_PLANAR2
    defb    16                  ; two planes of 8 pixel rows
    defb    2                   ; flags  = TILE_FLAG_LSB_LEFT: the left pixel is bit 0
