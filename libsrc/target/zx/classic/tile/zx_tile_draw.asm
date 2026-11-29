; Tile backend for the ZX screen layout: the ZX Spectrum and SAM mode 1.
;
; A tile is 9 bytes: 8 pixel rows, then the hardware attribute byte (flash,
; bright, paper, ink, as the ULA reads it). It is copied straight to the screen
; and its attribute cell. On the SAM the screen is paged in around the copy,
; as the console does, so the art table has to be in low memory.
;
; enter: a = id, c = x, b = y

    MODULE  zx_tile_draw

    SECTION code_driver
    PUBLIC  __zx_tile_draw

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
  IF    FORsam
    EXTERN  SCREEN_BASE
    EXTERN  __sam_graphics_pagein
    EXTERN  __sam_graphics_pageout
    defc    SCREEN_H = +(SCREEN_BASE/256)
  ELSE
    defc    SCREEN_H = 0x40
  ENDIF

__zx_tile_draw:
    ld      d,a
    ld      a,(__tile_nat_first)
    ld      e,a
    ld      a,d
    sub     e
    ret     c                   ; below the registered ids
    ld      e,a                 ; e = index
    ld      a,(__tile_nat_n)
    cp      e
    ret     z
    ret     c                   ; index >= n: not defined, draw nothing
    ld      l,e
    ld      h,0
    ld      d,h                 ; de = index
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 8
    add     hl,de               ; * 9
    ld      de,(__tile_nat_art)
    add     hl,de               ; hl = the tile
    ld      a,b                 ; the cell's address on the screen
    rrca
    rrca
    rrca
    and     248
    or      c
    ld      e,a
    ld      a,b
    and     0x18
    or      SCREEN_H
    ld      d,a
  IF    FORsam
    call    __sam_graphics_pagein   ; uses a, bc, af'
  ENDIF
    ld      a,(hl)
    ld      (de),a
    inc     hl
    inc     d
    ld      a,(hl)
    ld      (de),a
    inc     hl
    inc     d
    ld      a,(hl)
    ld      (de),a
    inc     hl
    inc     d
    ld      a,(hl)
    ld      (de),a
    inc     hl
    inc     d
    ld      a,(hl)
    ld      (de),a
    inc     hl
    inc     d
    ld      a,(hl)
    ld      (de),a
    inc     hl
    inc     d
    ld      a,(hl)
    ld      (de),a
    inc     hl
    inc     d
    ld      a,(hl)
    ld      (de),a
    inc     hl
    inc     d
    ld      a,(hl)              ; the attribute byte
    ld      c,a
    dec     d                   ; back on the last pixel row
    ld      a,d
    rrca
    rrca
    rrca
    and     3
    or      +(SCREEN_H+24)
    ld      d,a                 ; the attribute cell
    ld      a,c
    ld      (de),a
  IF    FORsam
    call    __sam_graphics_pageout
  ENDIF
    ret
