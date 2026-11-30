; Tile backend for the ZX Next's hardware tilemap: draw.
;
; A cell is a byte (the tile number) or a word: the tile number, then an
; attribute (palette offset in bits 7-4, mirror and rotate below). The attribute
; is 0 here: palette offset 0, no mirror, no rotate. In the byte mode the hardware gives every tile
; the attribute from $6C. Cells are at the map base + (y * cols + x) * bytes, with
; cols, the cell size and the base as the layout was when the backend was last
; told to forget (zxn_tile_regs.asm).
;
; An id outside the range given to tile_art_table is not drawn.
;
; run:  hl = n ids (words), a = n (1..255), c = x of the first, b = y
; draw: de = id, c = x, b = y

    MODULE  zxn_tile_draw

    SECTION code_clib
    PUBLIC  __zxn_tile_draw
    PUBLIC  __zxn_tile_run

    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __zxn_tile_cols
    EXTERN  __zxn_tile_attr
    EXTERN  __zxn_tile_map

__zxn_tile_draw:
    ld      (one_id),de
    ld      hl,one_id
    ld      a,1

__zxn_tile_run:
    ld      (r_ids),hl
    ld      (r_n),a
    ld      a,(__zxn_tile_cols)
    ld      e,a
    ld      d,b
    mul     d,e                 ; y * cols
    ld      a,c
    add     de,a                ; + x
    ex      de,hl
    ld      a,(__zxn_tile_attr)
    and     a
    jr      z,small
    add     hl,hl               ; a word a cell
small:
    ld      de,(__zxn_tile_map)
    add     hl,de
    ld      (r_dest),hl
cell:
    ld      hl,(r_ids)
    ld      e,(hl)
    inc     hl
    ld      d,(hl)
    inc     hl
    ld      (r_ids),hl
    ld      (r_id),de
    ld      hl,(__tile_nat_first)
    ex      de,hl               ; hl = the id, de = the first registered
    or      a
    sbc     hl,de               ; hl = the index
    jr      c,next              ; below the registered ids
    push    hl
    ld      de,(__tile_nat_n)
    sbc     hl,de               ; carry set when the index is below n
    pop     hl
    jr      nc,next             ; not defined: draw nothing
    ld      hl,(r_dest)
    ld      a,(r_id)
    ld      (hl),a
    ld      a,(__zxn_tile_attr)
    and     a
    jr      z,next
    inc     hl
    ld      (hl),0
next:
    ld      hl,(r_dest)
    ld      a,(__zxn_tile_attr)
    inc     a                   ; 1 or 2 bytes a cell
    ld      e,a
    ld      d,0
    add     hl,de
    ld      (r_dest),hl
    ld      hl,r_n
    dec     (hl)
    jr      nz,cell
    ret

    SECTION bss_clib

r_ids:      defw    0
r_dest:     defw    0
r_id:       defw    0
r_n:        defb    0
one_id:     defw    0
