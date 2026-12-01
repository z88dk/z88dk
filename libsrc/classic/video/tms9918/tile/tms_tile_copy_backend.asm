; The pattern copy backend for TMS9918 graphics II (for tile16_init, and any program
; with more than 255 tiles), as a block of jps for tile_backend_install

    MODULE  tms_tile_copy_backend

    SECTION code_video_vdp
    PUBLIC  __tms9918_tile_copy_backend

    EXTERN  __tile_draw_art_none
    EXTERN  __tile_glyph_none
    EXTERN  __tms9918_tile_copy_draw
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_define
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget
    EXTERN  __tile_run_draw

; hl = table, de = first id, bc = n
copy_art:
    ld      a,16
    jp      __tile_nat_art_table

copy_caps:
    ld      hl,caps
    ret

    SECTION rodata_video_vdp

__tms9918_tile_copy_backend:
    jp      __tms9918_tile_copy_draw
    jp      copy_art
    jp      __tile_nat_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      copy_caps
    jp      __tile_run_draw
    jp      __tile_draw_art_none            ; draw_art
    jp      __tile_glyph_none               ; glyph

caps:
    defb    3                   ; level  = TILE_ATTR_ROWS
    defb    5                   ; format = TILE_FMT_1BPP_ROWCOL
    defb    16                  ; 8 pattern rows and 8 colour bytes
    defb    0
