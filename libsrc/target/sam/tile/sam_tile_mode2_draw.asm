; Tile backend for SAM mode 2: 1bpp, 32 bytes a pixel row, with an attribute
; byte for each pixel row 8k above (so a tile can have up to 8 attributes).
;
; A tile is 16 bytes: 8 pixel rows, then the 8 attribute bytes for them (ZX
; attribute format). The screen is paged in around the copy, as the console
; does, so the art table has to be in low memory.
;
; enter: de = id, c = x, b = y

    MODULE  sam_tile_mode2_draw

    SECTION code_driver
    PUBLIC  __sam_tile_mode2_draw

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  SCREEN_BASE
    EXTERN  __sam_graphics_pagein
    EXTERN  __sam_graphics_pageout

    EXTERN  THIS_FUNCTION_ONLY_WORKS_WITH_RAM_SUBTYPES
    defc    __subtype_protection=THIS_FUNCTION_ONLY_WORKS_WITH_RAM_SUBTYPES

__sam_tile_mode2_draw:
    ld      hl,(__tile_nat_first)
    ex      de,hl               ; hl = the id, de = the first registered
    or      a
    sbc     hl,de               ; hl = the index
    ret     c                   ; below the registered ids
    push    hl
    ld      de,(__tile_nat_n)
    sbc     hl,de               ; carry set when the index is below n
    pop     hl
    ret     nc                  ; not defined: draw nothing
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 16
    ld      de,(__tile_nat_art)
    add     hl,de               ; hl = the tile
    ld      a,+(SCREEN_BASE/256)
    add     a,b
    ld      d,a                 ; a character row is 256 bytes
    ld      e,c
    call    __sam_graphics_pagein   ; uses a, bc, af'
    ld      b,h
    ld      c,l                 ; bc = the tile
    ex      de,hl               ; hl = the cell
    ld      de,32               ; a pixel row is 32 bytes
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    dec     h                   ; eight rows of 32: back to the top of the cell
    set     5,h                 ; and 8k up for the attributes
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    call    __sam_graphics_pageout
    ret
