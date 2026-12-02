; Tile backend for the ZX Next's hardware tilemap: define tiles.
;
; A tile is 32 bytes, the hardware's own: 8 pixel rows of 4 bytes, two 4 bit
; pixels a byte, the left one in the high nibble, each a colour index into the
; tilemap palette (offset by the cell's palette offset, which is 0 here). The
; tile definitions are ordinary memory, so this is a copy to base + id * 32.
; Only ids in the range given to tile_art_table are taken, and the art is not
; kept: tile_art_table's table is not used.
;
; enter: hl = source, de = first id, bc = n

    MODULE  zxn_tile_define

    SECTION code_tile
    PUBLIC  __zxn_tile_define

    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __zxn_tile_defs

__zxn_tile_define:
    push    hl                  ; source
    push    de                  ; first
    ld      hl,(__tile_nat_n)
    ld      a,h
    or      l
    jr      z,leave             ; no range registered
    ld      a,b
    or      c
    jr      z,leave
    ld      hl,(__tile_nat_first)
    ex      de,hl               ; hl = first, de = the registered first
    or      a
    sbc     hl,de
    jr      c,leave             ; below the registered range
    add     hl,bc
    jr      c,leave
    ld      de,(__tile_nat_n)
    or      a
    sbc     hl,de
    jr      c,fits
    jr      nz,leave            ; past the registered range
fits:
    ld      h,b
    ld      l,c
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; n * 32 bytes
    ld      b,h
    ld      c,l
    pop     hl                  ; first
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    ld      de,(__zxn_tile_defs)
    add     hl,de
    ex      de,hl               ; de = where the tiles go
    pop     hl                  ; source
    ldir
    ret
leave:
    pop     de
    pop     hl
    ret
