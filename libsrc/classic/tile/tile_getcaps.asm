; const struct tile_caps *tile_getcaps(void)
;
; What the installed backend can do and the art it wants (slot 15).
; hl = the four bytes after the table of jps (the backend's caps are copied there)
    SECTION code_tile
    PUBLIC  tile_getcaps
    PUBLIC  _tile_getcaps
    EXTERN  __tile_vec

tile_getcaps:
_tile_getcaps:
    ld      hl,__tile_vec + 24
    ret
