; Choose the tile backend for the Pasopia 7 console mode.
;
; The graphics mode (mode 2, fine graph, 320 x 200 in 8 colours): the colour
; planes backend. The text modes get the generic console one.
;
; tile_init calls this, and so does start-up, so the tile calls work before
; tile_init. A mode set after tile_init needs tile_init (or this) called again.

    MODULE  pasopia7_tile_backend_select

    SECTION code_tile
    PUBLIC  tile_backend_select

    EXTERN  asm_tile_backend_install
    EXTERN  __pasopia7_mode
    EXTERN  __pasopia7_tile_backend
    EXTERN  __tile_backend_generic

tile_backend_select:
    ld      a,(__pasopia7_mode)
    ld      hl,__tile_backend_generic
    cp      2
    jr      nz,install
    ld      hl,__pasopia7_tile_backend
install:
    jp      asm_tile_backend_install

    SECTION code_crt_init

    call    tile_backend_select
