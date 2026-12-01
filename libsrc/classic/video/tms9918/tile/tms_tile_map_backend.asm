; The tilemap backend for TMS9918 graphics II (for tile_init: ids of 8 bits), as a
; block of jps for tile_backend_install

    MODULE  tms_tile_map_backend

    SECTION code_video_vdp
    PUBLIC  __tms9918_tile_map_backend

    EXTERN  __tile_draw_art_none
    EXTERN  __tile_glyph_none
    EXTERN  __tms9918_tile_map_draw
    EXTERN  __tms9918_tile_map_define
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_n
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget
    EXTERN  __tile_run_draw

; hl = table (not used: the art goes to VRAM), de = first id, bc = n
; Names are 8 bits, so ids 0 to 254 only: anything else registers nothing.
map_art:
    ld      a,d
    or      b
    jr      nz,none
    ld      a,e
    add     a,c
    jr      c,none
    ld      a,16
    jp      __tile_nat_art_table
none:
    ld      hl,0
    ld      (__tile_nat_n),hl
    ret

map_caps:
    ld      hl,caps
    ret

    SECTION rodata_video_vdp

__tms9918_tile_map_backend:
    jp      __tms9918_tile_map_draw
    jp      map_art
    jp      __tms9918_tile_map_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      map_caps
    jp      __tile_run_draw
    jp      __tile_draw_art_none            ; draw_art
    jp      __tile_glyph_none               ; glyph

caps:
    defb    3                   ; level  = TILE_ATTR_ROWS
    defb    5                   ; format = TILE_FMT_1BPP_ROWCOL
    defb    16                  ; 8 pattern rows and 8 colour bytes
    defb    0
