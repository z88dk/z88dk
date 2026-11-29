; Generic console backend, slot 15: returns hl = the caps.
;
; Ids 32..254 are console characters whose art is
; defined with tile_define (8 bytes, 1bpp) once tile_art_table has been
; called. Colour is one ink and paper per id (tile_attr_table), set through
; the console's set_ink and set_paper.

    SECTION code_clib
    PUBLIC  __tile_gen_getcaps

__tile_gen_getcaps:
    ld      hl,caps
    ret

    SECTION rodata_clib

caps:
    defb    1                   ; level  = TILE_ATTR1 (tile_attr_table)
    defb    1                   ; format = TILE_FMT_1BPP
    defb    8                   ; bytes per tile
    defb    0                   ; flags
