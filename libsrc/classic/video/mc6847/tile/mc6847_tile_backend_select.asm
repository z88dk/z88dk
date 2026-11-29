; Choose the tile backend for the MC6847 mode the console is in.
;
; Hires (mode 1, 256 pixels across, 1 bit a pixel, 32 bytes a row): the mono
; backend, which draws the tile's 8 bytes straight into the screen. Any other
; mode gets the generic console backend. The machines that have no hires mode
; (the VZ, FC-100, PHC-20) keep the engine's own select.
;
; The SPC-1000 also has a TMS9918, so its select is in the TMS9918 tile code.
;
; tile_init calls this, and so does start-up, so the tile calls work before
; tile_init. A mode set after tile_init needs tile_init (or this) called again.

    MODULE  mc6847_tile_backend_select

    INCLUDE "classic/video/mc6847/mc6847.inc"

IF MC6847_HAS_HIRES & !FORspc1000

    SECTION code_clib
    PUBLIC  tile_backend_select

    EXTERN  asm_tile_backend_install
    EXTERN  __mc6847_mode
    EXTERN  __mc6847_tile_backend
    EXTERN  __tile_backend_generic

tile_backend_select:
    ld      a,(__mc6847_mode)
    ld      hl,__tile_backend_generic
    cp      1
    jr      nz,install
    ld      hl,__mc6847_tile_backend
install:
    jp      asm_tile_backend_install

    SECTION code_crt_init

    call    tile_backend_select

ENDIF
