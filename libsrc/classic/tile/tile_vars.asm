; Tile engine state, shared by the tile_* routines

    SECTION bss_tile
    PUBLIC  __tile_shadow
    PUBLIC  __tile_cols
    PUBLIC  __tile_rows
    PUBLIC  __tile_art
    PUBLIC  __tile_fontptr
    PUBLIC  __tile_glyphs
    PUBLIC  __tile_udgptr
    PUBLIC  __tile_dirty
    PUBLIC  __tile_vec
    PUBLIC  __tile_nat_art
    PUBLIC  __tile_nat_first
    PUBLIC  __tile_nat_n
    PUBLIC  __tile_nat_stride
    PUBLIC  __tile16_shadow
    PUBLIC  __tile16_cols
    PUBLIC  __tile16_rows
    PUBLIC  __tile_wide
    PUBLIC  __tile_ox
    PUBLIC  __tile_oy
    PUBLIC  __tile_first
    PUBLIC  __tile_end
    PUBLIC  __tile_attr_first
    PUBLIC  __tile_attr_n
    PUBLIC  __tile_attrs
    PUBLIC  __tile_curattr
    PUBLIC  __tile_curvalid

__tile_shadow:  defw    0      ; cols*rows bytes, owned by the caller
__tile_cols:    defb    0
__tile_rows:    defb    0
__tile_art:     defw    0      ; art for id 32, as if the table held ids 32..255 (0 = no table)
__tile_first:   defb    0      ; first id the caller's table holds
__tile_end:     defb    0      ; one past the last
__tile_fontptr: defw    0      ; art table -> ids 32..127, as the console wants it
__tile_glyphs:   defw    0      ; tile_glyph_font: the address glyph 0 would have (8 bytes a glyph)
__tile_udgptr:  defw    0      ; art table + 96*8 -> ids 128..255
__tile_dirty:   defb    0      ; art changed since the console was told
__tile_attrs:   defw    0      ; attribute table, or 0 for none
__tile_attr_first: defb 0      ; id of its first entry
__tile_attr_n:  defb    0      ; entries
__tile_curattr: defb    0      ; attribute the console was last given
__tile_curvalid:defb    0      ; 0 = unknown, so the next draw sets it

; The backend, as nine jps (see tile.h for the slots). tile_backend_install
; copies a backend's block of jps over it.
__tile_vec:     defs    27

; Art for the native backends, which keep it as the caller gave it: n tiles of
; stride bytes for ids first..first+n-1
__tile_nat_art:     defw    0
__tile_nat_first:   defw    0
__tile_nat_n:       defw    0   ; 0 = no art registered
__tile_nat_stride:  defb    0

; The 16 bit front end (tile16_*): its own shadow, of words
__tile16_shadow:    defw    0      ; cols*rows words, owned by the caller
__tile16_cols:      defb    0
__tile16_rows:      defb    0

; Where the engine's top left cell is on the screen (tile_set_origin): added to
; every cell the backend is asked to draw. The shadow does not see it.
__tile_ox:          defb    0
__tile_oy:          defb    0
__tile_wide:        defb    0       ; 1 once tile16_init has been called, 0 for tile_init

; The glyph slot, for a program that calls it directly (asm_tile_glyph; tile_glyph_callee.asm is the C wrapper)
    PUBLIC  asm_tile_glyph
    defc    asm_tile_glyph = __tile_vec + 24
