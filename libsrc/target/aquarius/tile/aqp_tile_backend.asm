; The backend for the Aquarius+ hardware tilemap, as a block of jps for
; tile_backend_install

    MODULE  aqp_tile_backend

    SECTION code_tile
    PUBLIC  __aqp_tile_backend

    EXTERN  __tile_draw_art_none
    EXTERN  __tile_glyph_none
    EXTERN  __aqp_tile_draw
    EXTERN  __aqp_tile_run
    EXTERN  __aqp_tile_define
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_n
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget

; hl = table (not used: the art goes into the video RAM), de = first id, bc = n.
; The video RAM's first 4K is the tile map, so the tiles are 128 to 511.
tile_art:
    ld      a,d
    cp      0
    jr      nz,high
    ld      a,e
    cp      128
    jr      c,none              ; overlaps the tile map
high:
    push    de
    ld      h,d
    ld      l,e
    add     hl,bc               ; first + n
    jr      c,none_pop
    ld      de,512
    or      a
    sbc     hl,de
    jr      c,fits              ; ends below 512
    jr      nz,none_pop         ; past it
fits:
    pop     de
    ld      hl,0
    ld      a,32
    jp      __tile_nat_art_table
none_pop:
    pop     de
none:
    ld      hl,0
    ld      (__tile_nat_n),hl
    ret

tile_caps:
    ld      hl,caps
    ret

    SECTION rodata_tile

__aqp_tile_backend:
    jp      __aqp_tile_draw
    jp      tile_art
    jp      __aqp_tile_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      tile_caps
    jp      __aqp_tile_run
    jp      __tile_draw_art_none            ; draw_art
    jp      __tile_glyph_none               ; glyph

caps:
    defb    2                   ; level  = TILE_COLOUR
    defb    4                   ; format = TILE_FMT_CHUNKY4
    defb    32                  ; 8 pixel rows of 4 bytes
    defb    0
