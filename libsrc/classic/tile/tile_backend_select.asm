; Pick the backend for the console's current mode. tile_init calls this.
;
; This is the generic console backend. A target library that has its own
; backends provides a tile_backend_select of the same name, which looks at the
; mode the console is in, loads hl with that mode's backend and jumps to
; asm_tile_backend_install. The target's library is searched first, so its
; version is the one linked.
;
; The default backend is also installed at start-up, so the tile calls are safe
; before tile_init (registering tables first is a natural order). A target
; version should do the same from its own code_crt_init.

    SECTION code_tile
    PUBLIC  tile_backend_select

    EXTERN  asm_tile_backend_install
    EXTERN  __tile_backend_generic
    EXTERN  __tile_vec

tile_backend_select:
    ld      hl,__tile_backend_generic
    jp      asm_tile_backend_install

    SECTION code_crt_init

    ld      hl,__tile_backend_generic
    ld      de,__tile_vec
    ld      bc,28
    ldir
