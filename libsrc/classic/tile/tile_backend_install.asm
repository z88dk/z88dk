; void tile_backend_install(const void *backend) __z88dk_fastcall
;
; Make a backend current: copy its seven jps (21 bytes) over the table the engine
; calls through. Nothing is moved or relocated. The backend's state is
; forgotten by the caller's next tile_init or tile_invalidate.

    SECTION code_tile
    PUBLIC  tile_backend_install
    PUBLIC  _tile_backend_install
    PUBLIC  asm_tile_backend_install

    EXTERN  __tile_vec

tile_backend_install:
_tile_backend_install:
asm_tile_backend_install:
    ld      de,__tile_vec
    ld      bc,24
    ldir
    ret
