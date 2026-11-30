; int tile_flush(void)
;
; Hand the art to wherever the backend keeps it. 0, or -1 if it cannot (slot 9).

    SECTION code_tile
    PUBLIC  tile_flush
    PUBLIC  _tile_flush

    EXTERN  __tile_vec

tile_flush:
_tile_flush:
    jp      __tile_vec+9
