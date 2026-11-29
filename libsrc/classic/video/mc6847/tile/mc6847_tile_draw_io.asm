; Tile backend for the SPC-1000's hires mode: as mc6847_tile_draw.asm, but the
; video memory is in I/O space. A byte is written with out (c),a with bc as its
; address, y * 256 + x for the first pixel row of a cell and 32 more for each
; row. A cell's low address byte is at most 31 + 7 * 32 = 255, so it never
; carries into the high one.
;
; run:  hl = n ids (words), a = n (1..255), c = x of the first, b = y
; draw: de = id, c = x, b = y

    MODULE  mc6847_tile_draw_io

    INCLUDE "classic/video/mc6847/mc6847.inc"

IF MC6847_HAS_HIRES & MC6847_IOSPACE

    SECTION code_driver
    PUBLIC  __mc6847_tile_draw
    PUBLIC  __mc6847_tile_run

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n

__mc6847_tile_draw:
    ld      (one_id),de
    ld      hl,one_id
    ld      a,1

__mc6847_tile_run:
    ld      (r_ids),hl
    ld      (r_n),a
    ld      (r_dest),bc         ; DISPLAY is 0: the address is y * 256 + x
cell:
    ld      hl,(r_ids)
    ld      e,(hl)
    inc     hl
    ld      d,(hl)
    inc     hl
    ld      (r_ids),hl
    ld      hl,(__tile_nat_first)
    ex      de,hl               ; hl = the id, de = the first registered
    or      a
    sbc     hl,de               ; hl = the index
    jr      c,next            ; below the registered ids
    push    hl
    ld      de,(__tile_nat_n)
    sbc     hl,de               ; carry set when the index is below n
    pop     hl
    jr      nc,next           ; not defined: draw nothing
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 8
    ld      de,(__tile_nat_art)
    add     hl,de               ; hl = the tile
    ld      bc,(r_dest)
    ld      a,(hl)
    inc     hl
    out     (c),a
    ld      a,c
    add     a,32
    ld      c,a
    ld      a,(hl)
    inc     hl
    out     (c),a
    ld      a,c
    add     a,32
    ld      c,a
    ld      a,(hl)
    inc     hl
    out     (c),a
    ld      a,c
    add     a,32
    ld      c,a
    ld      a,(hl)
    inc     hl
    out     (c),a
    ld      a,c
    add     a,32
    ld      c,a
    ld      a,(hl)
    inc     hl
    out     (c),a
    ld      a,c
    add     a,32
    ld      c,a
    ld      a,(hl)
    inc     hl
    out     (c),a
    ld      a,c
    add     a,32
    ld      c,a
    ld      a,(hl)
    inc     hl
    out     (c),a
    ld      a,c
    add     a,32
    ld      c,a
    ld      a,(hl)
    inc     hl
    out     (c),a
next:
    ld      hl,(r_dest)
    inc     hl
    ld      (r_dest),hl
    ld      hl,r_n
    dec     (hl)
    jr      nz,cell
    ret

    SECTION bss_clib

r_ids:      defw    0
r_dest:     defw    0
r_n:        defb    0
one_id:     defw    0

ENDIF
