; void tile_art_table(void *table, uint8_t first, uint8_t n)
;
; Register the caller's art, n tiles of 8 bytes for ids first..first+n-1. What
; that means, and what is checked, is up to the backend (slot 3).

    SECTION code_clib
    PUBLIC  tile_art_table_callee
    PUBLIC  _tile_art_table_callee

    EXTERN  __tile_vec

tile_art_table_callee:
_tile_art_table_callee:
    pop     hl                  ; return address
    pop     de                  ; n (e)
    pop     bc                  ; first (c)
    ex      (sp),hl             ; hl = table, return address back
    ld      b,e                 ; b = n
    jp      __tile_vec+3
