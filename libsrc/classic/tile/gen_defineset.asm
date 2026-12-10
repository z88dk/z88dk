; Generic console backend, slot 6: copy n tiles of 8 bytes (one per pixel row,
; bit 7 on the left) into the art registered by tile_art_table, for ids
; first..first+n-1. A range that is not inside the registered one, or no art
; registered, does nothing.
;
; enter: hl = source art, de = first id, bc = n (both must fit in a byte)

    SECTION code_tile
    PUBLIC  __tile_gen_defineset

    EXTERN  __tile_art
    EXTERN  __tile_first
    EXTERN  __tile_end
    EXTERN  __tile_dirty

__tile_gen_defineset:
    ld      a,d
    or      b
    ret     nz                  ; ids above 255 are not console characters
    ld      b,c                 ; b = n
    ld      c,e                 ; c = first
    ex      de,hl               ; de = source art
    ld      hl,(__tile_art)
    ld      a,h
    or      l
    ret     z                   ; no art registered
    ld      a,b
    and     a
    ret     z
    ld      a,(__tile_first)
    ld      h,a
    ld      a,c
    cp      h
    ret     c                   ; below the registered range
    add     a,b
    ret     c
    ld      hl,__tile_end
    cp      (hl)
    jr      z,inrange
    ret     nc                  ; beyond the registered range
inrange:
    push    de                  ; source
    ld      l,b
    ld      h,0
    add     hl,hl
    add     hl,hl
    add     hl,hl
    push    hl                  ; length = n * 8
    ld      a,c
    sub     32
    ld      l,a
    ld      h,0
    add     hl,hl
    add     hl,hl
    add     hl,hl
    ld      de,(__tile_art)
    add     hl,de
    ex      de,hl               ; de = destination
    pop     bc
    pop     hl
    ldir
    ld      a,1
    ld      (__tile_dirty),a
    ret
