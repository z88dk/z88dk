; void tile_defineset(uint8_t first, uint8_t n, const void *art)
; void tile_define(uint8_t id, const void *art)
;
; Define n tiles, 8 bytes each, from art. What that means is up to the backend
; (slot 6).

    SECTION code_clib
    PUBLIC  tile_defineset_callee
    PUBLIC  _tile_defineset_callee
    PUBLIC  tile_define_callee
    PUBLIC  _tile_define_callee

    EXTERN  __tile_vec

tile_defineset_callee:
_tile_defineset_callee:
    pop     hl                  ; return address
    pop     de                  ; art
    pop     bc                  ; n (c)
    ex      (sp),hl             ; hl = first, return address back
    ld      b,c                 ; b = n
    ld      c,l                 ; c = first
    jp      __tile_vec+6

tile_define_callee:
_tile_define_callee:
    pop     hl                  ; return address
    pop     de                  ; art
    pop     bc                  ; id (c)
    push    hl
    ld      b,1
    jp      __tile_vec+6
