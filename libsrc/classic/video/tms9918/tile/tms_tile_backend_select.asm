; Choose the tile backend for the TMS9918 mode the console is in
; (__tms9918_screen_mode): graphics II gets the name table backend, any other
; mode the generic console one.
;
; tile_init calls this, and so does start-up, so the tile calls work before
; tile_init. A mode set after tile_init needs tile_init (or this) called again.

    MODULE  tms_tile_backend_select

    SECTION code_video_vdp
    PUBLIC  tile_backend_select

    EXTERN  asm_tile_backend_install
    EXTERN  __tms9918_screen_mode
    EXTERN  __tms9918_tile_mode2_backend
    EXTERN  __tile_backend_generic

tile_backend_select:
    ld      a,(__tms9918_screen_mode)
    ld      hl,__tms9918_tile_mode2_backend
    cp      2
    jp      z,asm_tile_backend_install
    ld      hl,__tile_backend_generic
    jp      asm_tile_backend_install

    SECTION code_crt_init

    call    tile_backend_select
