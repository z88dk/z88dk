; The Multi 8 tile backend's doubling table: 512 bytes on a 256 byte boundary
; (the left byte of each art byte, then the right), built by
; __multi8_tile_dbl_init.
;
; The draw reads it while a plane is paged over $8000-$BFFF, so it has to be
; below $8000 or above $BFFF. A program whose uninitialised data is above
; $8000 says where it goes with
;
;     -pragma-export:__tile_double_table=0xF800
;
; (256 byte aligned, with 512 bytes free there). That defines the symbol, so
; this module is not linked and the 767 bytes below are not used.

    MODULE  multi8_tile_double_table

    SECTION bss_tile
    PUBLIC  __tile_double_table

__tile_double_table:
    defs    512 + 255
