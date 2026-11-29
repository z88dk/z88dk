; The backend for TMS9918 graphics II, as a block of jps for
; tile_backend_install

    MODULE  tms_tile_mode2_backend

    SECTION code_video_vdp
    PUBLIC  __tms9918_tile_mode2_backend

    EXTERN  __tms9918_tile_mode2_draw
    EXTERN  __tms9918_tile_mode2_define
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget

; hl = table (not used: the art goes to VRAM), c = first id, b = n
mode2_art:
    ld      a,16
    jp      __tile_nat_art_table

mode2_caps:
    ld      hl,caps
    ret

    SECTION rodata_video_vdp

__tms9918_tile_mode2_backend:
    jp      __tms9918_tile_mode2_draw
    jp      mode2_art
    jp      __tms9918_tile_mode2_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      mode2_caps

caps:
    defb    3                   ; level  = TILE_ATTR_ROWS
    defb    5                   ; format = TILE_FMT_1BPP_ROWCOL
    defb    16                  ; 8 pattern rows and 8 colour bytes
    defb    0
