; Tile backend for the ZX Next's hardware tilemap: read the layout the console
; (or the program) has set up, once, so the draws do not have to.
;
; The tilemap control register ($6B) says 40 or 80 columns (bit 6) and whether a
; cell is a byte or a word with an attribute (bit 5). The 512 tile mode (bit 1) is
; not supported: ids are 0 to 255 (see tile.h).
; $6E and $6F are the tile map's and the tile definitions' bases, in 256 byte
; pages from $4000, which is how the console reads them.
;
; Called from the backend's forget slot, so tile_init and tile_invalidate pick up
; a layout that has changed.

    MODULE  zxn_tile_regs

    SECTION code_clib
    PUBLIC  __zxn_tile_regs
    PUBLIC  __zxn_tile_cols
    PUBLIC  __zxn_tile_attr
    PUBLIC  __zxn_tile_map
    PUBLIC  __zxn_tile_defs

    defc    IO_REG = $243B
    defc    REG_CONTROL = $6B
    defc    REG_MAP = $6E
    defc    REG_DEFS = $6F

__zxn_tile_regs:
    ld      bc,IO_REG
    ld      a,REG_CONTROL
    out     (c),a
    inc     b                   ; $253B: the register's value
    in      d,(c)               ; d = the control register
    ld      a,40
    bit     6,d
    jr      z,cols40
    ld      a,80
cols40:
    ld      (__zxn_tile_cols),a
    xor     a
    bit     5,d
    jr      nz,bytes            ; byte tiles: no attribute
    inc     a
bytes:
    ld      (__zxn_tile_attr),a ; 1 = a word a cell
    dec     b
    ld      a,REG_MAP
    out     (c),a
    inc     b
    in      a,(c)
    add     a,$40
    ld      (__zxn_tile_map+1),a
    dec     b
    ld      a,REG_DEFS
    out     (c),a
    inc     b
    in      a,(c)
    add     a,$40
    ld      (__zxn_tile_defs+1),a
    xor     a
    ld      (__zxn_tile_map),a
    ld      (__zxn_tile_defs),a
    ret

    SECTION bss_clib

__zxn_tile_cols:    defb    0   ; 40 or 80
__zxn_tile_attr:    defb    0   ; 1 if a cell is a word (tile, attribute), 0 for a byte
__zxn_tile_map:     defw    0   ; the tile map
__zxn_tile_defs:    defw    0   ; the tile definitions
