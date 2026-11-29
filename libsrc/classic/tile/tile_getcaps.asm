; const struct tile_caps *tile_getcaps(void)
;
; What the installed backend can do and the art it wants (slot 15).

    SECTION code_clib
    PUBLIC  tile_getcaps
    PUBLIC  _tile_getcaps

    EXTERN  __tile_vec

tile_getcaps:
_tile_getcaps:
    jp      __tile_vec+15
