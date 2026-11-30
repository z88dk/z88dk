; void tile_defineset(uint16_t first, uint16_t n, const void *art)
; void tile_define(uint16_t id, const void *art)
;
; Define n tiles from art. What that means is up to the backend (slot 6).

    SECTION code_tile
    PUBLIC  tile_defineset_callee
    PUBLIC  _tile_defineset_callee
    PUBLIC  tile_define_callee
    PUBLIC  _tile_define_callee

    EXTERN  __tile_vec

tile_defineset_callee:
_tile_defineset_callee:
    pop     hl                  ; return address
    pop     de                  ; art
    pop     bc                  ; n
    ex      (sp),hl             ; hl = first, return address back
    ex      de,hl               ; hl = art, de = first
    jp      __tile_vec+6

tile_define_callee:
_tile_define_callee:
    pop     hl                  ; return address
    pop     de                  ; art
    pop     bc                  ; id
    push    hl
    ld      h,d
    ld      l,e                 ; hl = art
    ld      d,b
    ld      e,c                 ; de = id
    ld      bc,1
    jp      __tile_vec+6
