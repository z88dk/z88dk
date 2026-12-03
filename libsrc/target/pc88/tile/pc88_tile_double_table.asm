; The PC-8801 doubled tile backend's doubling table: 512 bytes on a 256 byte
; boundary (the left byte of each art byte, then the right), built by
; __pc88_tile_dbl_init.
;
; The draw reads it while a plane is paged over $C000-$FFFF, so it has to be
; below $C000. A program whose uninitialised data runs past that says where it
; goes with
;
;     -pragma-export:__tile_double_table=0xB100
;
; (256 byte aligned, with 512 bytes free there). That defines the symbol, so
; this module is not linked and the 767 bytes below are not used.

    MODULE  pc88_tile_double_table

    SECTION bss_tile
    PUBLIC  __tile_double_table

__tile_double_table:
    defs    512 + 255
