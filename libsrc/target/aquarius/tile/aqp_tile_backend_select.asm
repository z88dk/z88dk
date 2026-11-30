; Choose the tile backend for the Aquarius+ video mode the console is in.
;
; The tilemap mode (VCTRL bits 2-1 = 01): the hardware tilemap backend. Any
; other mode gets the generic console one. __aquarius_mode is what the console
; last wrote to VCTRL (console_ioctl SET_MODE); text can be on as well, over the
; tiles.
;
; tile_init calls this, and so does start-up, so the tile calls work before
; tile_init. A mode set after tile_init needs tile_init (or this) called again.

    MODULE  aqp_tile_backend_select

    SECTION code_tile
    PUBLIC  tile_backend_select

    EXTERN  asm_tile_backend_install
    EXTERN  __aquarius_mode
    EXTERN  __aqp_tile_backend
    EXTERN  __tile_backend_generic

tile_backend_select:
    ld      a,(__aquarius_mode)
    and     @00000110
    cp      @00000010
    ld      hl,__tile_backend_generic
    jr      nz,install
    ld      hl,__aqp_tile_backend
install:
    jp      asm_tile_backend_install

    SECTION code_crt_init

    call    tile_backend_select
