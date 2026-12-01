; const struct tile_caps *tile_getcaps(void)
;
; What the installed backend can do and the art it wants (slot 15).
; An alias of the backend's slot in the table of jps (no code of its own).
    PUBLIC  tile_getcaps
    PUBLIC  _tile_getcaps
    EXTERN  __tile_vec
    defc    tile_getcaps = __tile_vec + 15
    defc    _tile_getcaps = __tile_vec + 15
