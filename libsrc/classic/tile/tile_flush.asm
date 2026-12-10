; int tile_flush(void)
;
; Hand the art to wherever the backend keeps it. 0, or -1 if it cannot (slot 9).
; An alias of the backend's slot in the table of jps (no code of its own).
    PUBLIC  tile_flush
    PUBLIC  _tile_flush
    EXTERN  __tile_vec
    defc    tile_flush = __tile_vec + 9
    defc    _tile_flush = __tile_vec + 9
