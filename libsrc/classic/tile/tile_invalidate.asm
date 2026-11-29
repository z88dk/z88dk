; void tile_invalidate(void)
;
; Forget what is on screen: every shadow cell becomes 255 ("unknown"),
; so the next tile_put / tile_map repaints, and forget the colour last set.

    SECTION code_clib
    PUBLIC  tile_invalidate
    PUBLIC  _tile_invalidate
    PUBLIC  asm_tile_invalidate

    EXTERN  __tile_shadow
    EXTERN  __tile_cols
    EXTERN  __tile_rows
    EXTERN  __tile_vec

tile_invalidate:
_tile_invalidate:
asm_tile_invalidate:
    call    __tile_vec+12       ; the backend forgets its state, e.g. the colour
    ld      a,(__tile_cols)
    ld      e,a
    ld      d,0
    ld      a,(__tile_rows)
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
    ld      b,h
    ld      c,l
    dec     bc                  ; bytes to propagate
    ld      hl,(__tile_shadow)
    ld      (hl),255
    ld      a,b
    or      c
    ret     z                   ; one cell only
    ld      d,h
    ld      e,l
    inc     de
    ldir
    ret
