; void tile16_put(uint8_t x, uint8_t y, uint16_t id)
;
; Draw one cell unless the shadow says that id is already there. Id 0xFFFF is
; never drawn.

    SECTION code_clib
    PUBLIC  tile16_put_callee
    PUBLIC  _tile16_put_callee
    PUBLIC  asm_tile16_put

    EXTERN  __tile16_shadow
    EXTERN  __tile16_cols
    EXTERN  __tile_vec
    EXTERN  __tile_ox
    EXTERN  __tile_oy

tile16_put_callee:
_tile16_put_callee:
    pop     hl                  ; return address
    pop     de                  ; id
    pop     bc                  ; y (c)
    ex      (sp),hl             ; hl = x, return address back on the stack
    ld      b,c                 ; b = y
    ld      c,l                 ; c = x

; enter: de = id, c = x, b = y
asm_tile16_put:
    ld      a,d
    and     e
    inc     a
    ret     z                   ; 0xFFFF
    push    de
    ld      a,(__tile16_cols)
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
    add     hl,hl               ; two bytes a cell
    ld      de,(__tile16_shadow)
    add     hl,de
    pop     de                  ; the id
    ld      a,(hl)
    cp      e
    jr      nz,changed
    inc     hl
    ld      a,(hl)
    cp      d
    ret     z                   ; already on screen
    dec     hl
changed:
    ld      (hl),e
    inc     hl
    ld      (hl),d
    ld      a,(__tile_ox)       ; the cell on the screen
    add     a,c
    ld      c,a
    ld      a,(__tile_oy)
    add     a,b
    ld      b,a
    jp      __tile_vec
