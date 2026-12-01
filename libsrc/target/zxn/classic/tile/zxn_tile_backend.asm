; The backend for the ZX Next's hardware tilemap, as a block of jps for
; tile_backend_install

    MODULE  zxn_tile_backend

    SECTION code_tile
    PUBLIC  __zxn_tile_backend

    EXTERN  __tile_draw_art_none
    EXTERN  __tile_glyph_none
    EXTERN  __zxn_tile_draw
    EXTERN  __zxn_tile_run
    EXTERN  __zxn_tile_define
    EXTERN  __zxn_tile_regs
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_n
    EXTERN  __tile_nat_flush

; hl = table (not used: the art goes into the tile definitions), de = first id,
; bc = n. The tile numbers are 8 bits: ids 0 to 255 only (the 512 tile mode's
; definitions would fill the 16K bank the ULA screen and the map are in).
tilemap_art:
    push    de
    ld      h,d
    ld      l,e
    add     hl,bc               ; first + n
    jr      c,none
    ld      de,256
    or      a
    sbc     hl,de
    jr      c,fits              ; ends below the limit
    jr      nz,none             ; past it
fits:
    pop     de
    ld      hl,0
    ld      a,32
    jp      __tile_nat_art_table
none:
    pop     de
    ld      hl,0
    ld      (__tile_nat_n),hl
    ret

; The layout may have changed since the last draw: read it again
tilemap_forget:
    jp      __zxn_tile_regs

tilemap_caps:
    ld      hl,caps
    ret

    SECTION rodata_tile

__zxn_tile_backend:
    jp      __zxn_tile_draw
    jp      tilemap_art
    jp      __zxn_tile_define
    jp      __tile_nat_flush
    jp      tilemap_forget
    jp      tilemap_caps
    jp      __zxn_tile_run
    jp      __tile_draw_art_none            ; draw_art
    jp      __tile_glyph_none               ; glyph

caps:
    defb    2                   ; level  = TILE_COLOUR
    defb    4                   ; format = TILE_FMT_CHUNKY4
    defb    32                  ; 8 pixel rows of 4 bytes
    defb    0
