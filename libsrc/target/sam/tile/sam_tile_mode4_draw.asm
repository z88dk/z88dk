; Tile backend for SAM mode 4: 4 bits a pixel (16 colours), 128 bytes a pixel
; row, the left pixel in the high nibble.
;
; A tile is 32 bytes: 8 pixel rows of 4 bytes, each byte two palette indexes.
; The screen is paged in around the copy, as the console does, so the art
; table has to be in low memory.
;
; enter: de = id, c = x, b = y

    MODULE  sam_tile_mode4_draw

    SECTION code_driver
    PUBLIC  __sam_tile_mode4_draw

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  SCREEN_BASE
    EXTERN  __sam_graphics_pagein
    EXTERN  __sam_graphics_pageout

    EXTERN  THIS_FUNCTION_ONLY_WORKS_WITH_RAM_SUBTYPES
    defc    __subtype_protection=THIS_FUNCTION_ONLY_WORKS_WITH_RAM_SUBTYPES

__sam_tile_mode4_draw:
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
    add     hl,hl
    add     hl,hl               ; * 32
    ld      de,(__tile_nat_art)
    add     hl,de               ; hl = the tile
    ld      a,b
    add     a,a
    add     a,a                 ; a character row is 1024 bytes
    add     a,+(SCREEN_BASE/256)
    ld      d,a
    ld      a,c
    add     a,a
    add     a,a                 ; a character is 4 bytes
    ld      e,a
    call    __sam_graphics_pagein   ; uses a, bc, af'
    ld      b,h
    ld      c,l                 ; bc = the tile
    ex      de,hl               ; hl = the cell
    ld      de,125              ; from the fourth byte of a row to the first of the next
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    add     hl,de
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    inc     hl
    ld      a,(bc)
    ld      (hl),a
    inc     bc
    call    __sam_graphics_pageout
    ret
