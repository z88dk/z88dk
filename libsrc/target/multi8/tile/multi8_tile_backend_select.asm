; Choose the tile backend for the screen the console is in.
;
; Multi 8: the colour planes backend when the console is in its graphics mode
; (mode 2, 80 bytes a pixel row, three planes), the generic console one in the
; text modes. tile_init calls this, and so does start-up, so the tile calls
; work before tile_init. A mode set after tile_init needs tile_init (or this)
; called again.

    MODULE  multi8_tile_backend_select

    SECTION code_clib
    PUBLIC  tile_backend_select

    EXTERN  asm_tile_backend_install
    EXTERN  __multi8_mode
    EXTERN  __multi8_tile_backend
    EXTERN  __multi8_tile_dbl_init
    EXTERN  __tile_backend_generic

tile_backend_select:
    ld      a,(__multi8_mode)
    ld      hl,__tile_backend_generic
    cp      2
    jr      nz,install
    call    __multi8_tile_dbl_init
    ld      hl,__multi8_tile_backend
install:
    jp      asm_tile_backend_install

    SECTION code_crt_init

    call    tile_backend_select
