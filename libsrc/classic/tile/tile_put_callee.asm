; void tile_put(uint8_t x, uint8_t y, uint8_t id)
;
; Draw one cell unless the shadow says it is already there.
; Id 255 is never drawn.

    SECTION code_clib
    PUBLIC  tile_put_callee
    PUBLIC  _tile_put_callee
    PUBLIC  asm_tile_put

    EXTERN  __tile_shadow
    EXTERN  __tile_cols
    EXTERN  __tile_vec
    EXTERN  __tile_ox
    EXTERN  __tile_oy

tile_put_callee:
_tile_put_callee:
    pop     hl                  ; return address
    pop     de                  ; id (e)
    pop     bc                  ; y (c)
    ex      (sp),hl             ; hl = x, return address back on the stack
    ld      b,c                 ; b = y
    ld      c,l                 ; c = x
    ld      a,e                 ; a = id

; enter: a = id, c = x, b = y
; uses:  af, de, hl and whatever the backend uses
asm_tile_put:
    cp      255
    ret     z
    push    af
    ld      a,(__tile_cols)
    ld      e,a
    ld      d,0
    ld      hl,0
    ld      a,b
    and     a
    jr      z,ydone
ymul:
    add     hl,de               ; hl = y * cols
    dec     a
    jr      nz,ymul
ydone:
    ld      e,c
    ld      d,0
    add     hl,de               ; + x
    ld      de,(__tile_shadow)
    add     hl,de
    pop     af
    cp      (hl)
    ret     z                   ; already on screen
    ld      (hl),a
    ld      e,a                 ; the backend takes a 16 bit id in de
    ld      d,0
    ld      a,(__tile_ox)       ; and the cell on the screen
    add     a,c
    ld      c,a
    ld      a,(__tile_oy)
    add     a,b
    ld      b,a
    jp      __tile_vec
