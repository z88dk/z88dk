; The backend for the MC6847's hires mode, as a block of jps for
; tile_backend_install

    MODULE  mc6847_tile_backend

    INCLUDE "classic/video/mc6847/mc6847.inc"

IF MC6847_HAS_HIRES

    SECTION code_tile
    PUBLIC  __mc6847_tile_backend

    EXTERN  __tile_draw_art_none
    EXTERN  __tile_glyph_none
    EXTERN  __mc6847_tile_draw
    EXTERN  __mc6847_tile_run
    EXTERN  __tile_nat_art_table
    EXTERN  __tile_nat_define
    EXTERN  __tile_nat_flush
    EXTERN  __tile_nat_forget

; hl = table, de = first id, bc = n
mono_art:
    ld      a,8
    jp      __tile_nat_art_table

mono_caps:
    ld      hl,caps
    ret

    SECTION rodata_tile

__mc6847_tile_backend:
    jp      __mc6847_tile_draw
    jp      mono_art
    jp      __tile_nat_define
    jp      __tile_nat_flush
    jp      __tile_nat_forget
    jp      mono_caps
    jp      __mc6847_tile_run
    jp      __tile_draw_art_none            ; draw_art
    jp      __tile_glyph_none               ; glyph

caps:
    defb    0                   ; level  = TILE_MONO: one ink and paper for the screen
    defb    1                   ; format = TILE_FMT_1BPP
    defb    8                   ; bytes per tile
    defb    0

ENDIF
