; void tile_art_table(void *table, uint16_t first, uint16_t n)
;
; Register the caller's art, n tiles for ids first..first+n-1. What that means,
; and what is checked, is up to the backend (slot 3).

    SECTION code_tile
    PUBLIC  tile_art_table_callee
    PUBLIC  _tile_art_table_callee

    EXTERN  __tile_vec

tile_art_table_callee:
_tile_art_table_callee:
    pop     hl                  ; return address
    pop     bc                  ; n
    pop     de                  ; first
    ex      (sp),hl             ; hl = table, return address back
    jp      __tile_vec+3
