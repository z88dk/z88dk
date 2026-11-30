; Tile backend for the Aquarius+ hardware tilemap: define tiles.
;
; A tile is 32 bytes, the hardware's own: 8 pixel rows of 4 bytes, two 4 bit
; pixels a byte, the left one in the high nibble, each a palette index (the
; tile palette, 16 colours, offset by the cell's palette bits, which are 0
; here). Tile n is at video RAM n * 32, so it is a copy to base + n * 32, with
; the video RAM paged in. Only ids in the range given to tile_art_table are
; taken; the art is not kept, so tile_art_table's table is not used.
;
; enter: hl = source, de = first id, bc = n

    MODULE  aqp_tile_define

    SECTION code_tile
    PUBLIC  __aqp_tile_define

    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __aquarius_video_base
    EXTERN  __aquarius_video_pagein
    EXTERN  __aquarius_video_pageout

__aqp_tile_define:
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
    ld      de,(__aquarius_video_base)
    add     hl,de
    ex      de,hl               ; de = where the tiles go
    pop     hl                  ; source
    ld      (src),hl            ; (the page-in uses hl)
    call    __aquarius_video_pagein
    ld      hl,(src)
    ldir
    call    __aquarius_video_pageout
    ret
leave:
    pop     de
    pop     hl
    ret

    SECTION bss_tile

src:        defw    0
