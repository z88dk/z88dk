; Tile backend for the MZ-800's graphics mode (320 x 200, four pens, two 1 bit planes: see mz800_tile_draw.asm) for art of one bit a pixel with the
; colours of each tile in a byte (caps level TILE_ATTR1, format TILE_FMT_1BPP_ATTRS): the table of tile_art_table is 8 * n bytes of art (a byte a pixel
; row, the left pixel in bit 7) and then n bytes of pens, one for each tile: the ink in bits 0-1 and the paper in bits 2-3 (a pen is plane I + 2 * plane II).
; An id with bit 15 set is the tile with its ink and paper swapped (a cursor). draw_art takes 8 bytes of art and the pens in a.
;
; A cell is composed in a buffer with the video RAM out, so the art table can be anywhere (the video RAM hides $8000-$9FFF while it is in): each art byte is
; mirrored (the planes have the left pixel in bit 0) and a plane's byte is (art AND A) XOR B, with A all ones if the ink's bit and the paper's differ in that plane
; and B all ones if the paper's bit is set. The buffer is then written to the planes (the write format $CC picks the plane; both are at the same addresses).
; The variables and the buffer are in the code (low RAM). Interrupts are off for the draw.
;
; run:      hl = n ids (words), a = n (1..255), c = x of the first, b = y
; draw:     de = id, c = x, b = y
; draw_art: hl = 8 bytes of art (not in $8000-$9FFF), a = the pens, c = x, b = y

    MODULE  mz800_tile_draw_1bpp

    SECTION code_tile
    PUBLIC  __mz800_tile_draw_1bpp
    PUBLIC  __mz800_tile_run_1bpp
    PUBLIC  __mz800_tile_draw_art_1bpp

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  l_push_di
    EXTERN  l_pop_ei

    defc    PORT_WF = $CC
    defc    PORT_VRAM_IN = $E0
    defc    PORT_VRAM_OUT = $E1

__mz800_tile_draw_1bpp:
    ld      (one_id),de
    ld      hl,one_id
    ld      a,1

__mz800_tile_run_1bpp:
    ld      (r_ids),hl
    ld      (r_n),a
    xor     a
    ld      (r_raw),a
    ld      hl,(__tile_nat_first)       ; the registered tiles, read now (the table may be in the window)
    ld      (r_first),hl
    ld      hl,(__tile_nat_n)
    ld      (r_count),hl
    ld      hl,(__tile_nat_art)
    ld      (r_art),hl
    jr      setup

__mz800_tile_draw_art_1bpp:
    ld      (r_src),hl
    ld      (r_pen),a
    ld      a,1
    ld      (r_raw),a
    ld      (r_n),a
    xor     a
    ld      (r_swap),a
setup:
    ; dest = $8000 + y * 320 + x
    ld      l,b
    ld      h,0
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; y * 64
    ld      a,h
    add     a,b                 ; + y * 256
    add     a,$80
    ld      h,a
    ld      b,0
    add     hl,bc               ; + x
    ld      (r_dest),hl
    call    l_push_di
cell:
    ld      a,(r_raw)
    and     a
    jr      nz,have
    ld      hl,(r_ids)
    ld      e,(hl)
    inc     hl
    ld      d,(hl)
    inc     hl
    ld      (r_ids),hl
    ld      a,d
    and     $80
    ld      (r_swap),a          ; bit 15: the pens swapped
    res     7,d
    ld      hl,(r_first)
    ex      de,hl               ; hl = the id, de = the first registered
    or      a
    sbc     hl,de               ; hl = the index
    jp      c,next              ; below the registered ids
    push    hl
    ld      de,(r_count)
    sbc     hl,de               ; carry set when the index is below n
    pop     hl
    jp      nc,next             ; not defined: draw nothing
    push    hl                  ; the index
    ld      hl,(r_count)
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; 8 * n: where the pens are
    ld      de,(r_art)
    add     hl,de
    pop     de                  ; de = the index
    add     hl,de
    ld      a,(hl)
    ld      (r_pen),a
    ex      de,hl               ; hl = the index
    add     hl,hl
    add     hl,hl
    add     hl,hl
    ld      de,(r_art)
    add     hl,de
    ld      (r_src),hl          ; the art
have:
    ; the pens in c (swapped if the id says so), and the masks in the loop below
    ld      a,(r_pen)
    ld      c,a
    ld      a,(r_swap)
    and     a
    jr      z,pens
    ld      a,c                 ; ink as paper, paper as ink
    and     3
    add     a,a
    add     a,a
    ld      b,a
    ld      a,c
    rrca
    rrca
    and     3
    or      b
    ld      c,a
pens:
    ld      a,c
    and     1                   ; plane I: the ink's bit,
    ld      b,a
    ld      a,c
    rrca
    rrca
    and     1                   ; ... the paper's
    ld      d,a
    xor     b
    neg                         ; all ones if they differ
    ld      (pa0+1),a
    ld      a,d
    neg
    ld      (pb0+1),a
    ld      a,c
    rrca
    and     1                   ; plane II
    ld      b,a
    ld      a,c
    rrca
    rrca
    rrca
    and     1
    ld      d,a
    xor     b
    neg
    ld      (pa1+1),a
    ld      a,d
    neg
    ld      (pb1+1),a
    ld      de,(r_src)
    ld      hl,buf
    exx
    ld      hl,buf + 8          ; (the alternate set is plane II's byte)
    exx
    ld      b,8
rows:
    ld      a,(de)
    inc     de
    ld      c,a                 ; mirror the byte (the left pixel to bit 0)
    rlca
    rlca
    xor     c
    and     $AA
    xor     c
    ld      c,a
    rlca
    rlca
    rlca
    rrc     c
    xor     c
    and     $66
    xor     c
    ld      c,a
pa0:
    and     0                   ; (patched: the masks for this cell)
pb0:
    xor     0
    ld      (hl),a
    inc     hl
    ld      a,c
pa1:
    and     0
pb1:
    xor     0
    exx
    ld      (hl),a
    inc     hl
    exx
    djnz    rows
    in      a,(PORT_VRAM_IN)    ; the video RAM in
    ld      de,buf
    ld      bc,40               ; from a pixel row to the next
    ld      a,1
    out     (PORT_WF),a         ; plane I
    ld      hl,(r_dest)
    REPT    7
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ENDR
    ld      a,(de)
    inc     de
    ld      (hl),a
    ld      a,2
    out     (PORT_WF),a         ; plane II
    ld      hl,(r_dest)
    REPT    7
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ENDR
    ld      a,(de)
    ld      (hl),a
    in      a,(PORT_VRAM_OUT)   ; the video RAM out again
next:
    ld      hl,(r_dest)
    inc     hl
    ld      (r_dest),hl
    ld      hl,r_n
    dec     (hl)
    jp      nz,cell
    call    l_pop_ei
    ret

    ; the variables are in the code (low RAM)
r_ids:      defw    0
r_dest:     defw    0
r_src:      defw    0
r_n:        defb    0
r_raw:      defb    0           ; 1: draw the art at r_src with the pens r_pen
r_pen:      defb    0
r_swap:     defb    0           ; $80: the pens are swapped
r_first:    defw    0           ; the registered tiles
r_count:    defw    0
r_art:      defw    0
one_id:     defw    0
buf:        defs    16          ; the cell: plane I's eight bytes, then plane II's
