; void tile16_init(uint8_t cols, uint8_t rows, uint16_t *shadow)
;
; Start the 16 bit engine. The shadow is cols*rows words, owned by the caller:
; each is the id last drawn in that cell, 0xFFFF for none. It is words so that
; the diff tells ids that differ in the top byte apart.
;
; This and tile_init are the two front ends of one engine; use one of them.

    SECTION code_clib
    PUBLIC  tile16_init_callee
    PUBLIC  _tile16_init_callee

    EXTERN  __tile16_shadow
    EXTERN  __tile16_cols
    EXTERN  __tile16_rows
    EXTERN  asm_tile16_invalidate
    EXTERN  tile_backend_select
    EXTERN  __tile_ox
    EXTERN  __tile_oy
    EXTERN  __tile_wide

tile16_init_callee:
_tile16_init_callee:
    pop     af                  ; return address
    pop     hl                  ; shadow
    pop     de                  ; rows (e)
    pop     bc                  ; cols (c)
    push    af
    ld      (__tile16_shadow),hl
    ld      a,c
    ld      (__tile16_cols),a
    ld      a,e
    ld      (__tile16_rows),a
    xor     a
    ld      (__tile_ox),a       ; the screen's top left
    ld      (__tile_oy),a
    inc     a                   ; a = 1: 16 bit ids
    ld      (__tile_wide),a
    call    tile_backend_select
    jp      asm_tile16_invalidate
