; The tile backend for the MZ-800: the console is always in the 320 x 200, four
; colour graphics mode (two planes), so it is always the planes backend. It is
; installed at start-up, and tile_init selects it again.

    MODULE  mz800_tile_backend_select

    SECTION code_clib
    PUBLIC  tile_backend_select

    EXTERN  asm_tile_backend_install
    EXTERN  __mz800_tile_backend

tile_backend_select:
    ld      hl,__mz800_tile_backend
    jp      asm_tile_backend_install

    SECTION code_crt_init

    call    tile_backend_select
