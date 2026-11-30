; void tile_init(uint8_t cols, uint8_t rows, uint8_t *shadow)
;
; The caller owns the shadow: cols*rows bytes, no malloc.

    SECTION code_clib
    PUBLIC  tile_init_callee
    PUBLIC  _tile_init_callee
    PUBLIC  asm_tile_init

    EXTERN  __tile_shadow
    EXTERN  __tile_cols
    EXTERN  __tile_rows
    EXTERN  asm_tile_invalidate
    EXTERN  tile_backend_select
    EXTERN  __tile_ox
    EXTERN  __tile_oy
    EXTERN  __tile_wide

tile_init_callee:
_tile_init_callee:
    pop     af                  ; return address
    pop     hl                  ; shadow
    pop     de                  ; rows (e)
    pop     bc                  ; cols (c)
    push    af

; enter: hl = shadow, e = rows, c = cols
asm_tile_init:
    ld      (__tile_shadow),hl
    ld      a,c
    ld      (__tile_cols),a
    ld      a,e
    ld      (__tile_rows),a
    xor     a
    ld      (__tile_ox),a       ; the screen's top left
    ld      (__tile_oy),a
    ld      (__tile_wide),a     ; a = 0: 8 bit ids
    call    tile_backend_select
    jp      asm_tile_invalidate
