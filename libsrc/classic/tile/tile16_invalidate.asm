; void tile16_invalidate(void)
;
; Forget what is on screen: every shadow word becomes 0xFFFF ("unknown"), so
; the next tile16_put repaints, and the backend forgets its own state.

    SECTION code_clib
    PUBLIC  tile16_invalidate
    PUBLIC  _tile16_invalidate
    PUBLIC  asm_tile16_invalidate

    EXTERN  __tile16_shadow
    EXTERN  __tile16_cols
    EXTERN  __tile16_rows
    EXTERN  __tile_vec

tile16_invalidate:
_tile16_invalidate:
asm_tile16_invalidate:
    call    __tile_vec+12       ; the backend forgets its state, e.g. the colour
    ld      a,(__tile16_cols)
    ld      e,a
    ld      d,0
    ld      a,(__tile16_rows)
    and     a
    ret     z
    ld      b,a
    ld      hl,0
count:
    add     hl,de               ; hl = cols * rows
    djnz    count
    ld      a,h
    or      l
    ret     z
    add     hl,hl               ; two bytes a cell
    ld      b,h
    ld      c,l
    dec     bc                  ; bytes to propagate
    ld      hl,(__tile16_shadow)
    ld      (hl),255
    ld      a,b
    or      c
    ret     z
    ld      d,h
    ld      e,l
    inc     de
    ldir
    ret
