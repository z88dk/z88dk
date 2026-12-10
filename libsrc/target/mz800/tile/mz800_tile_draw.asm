; Tile backend for the MZ-800's graphics mode: 320 x 200, four pens, two 1 bit
; planes (I and II; the pen is plane I + 2 * plane II), 40 bytes to a pixel row,
; in the video RAM that IN ($E0) pages in at $8000-$9FFF and IN ($E1) takes out
; again. The write format register ($CC) chooses the plane a write goes to (1 for
; plane I, 2 for plane II), both planes being at the same addresses. A cell is 8
; pixel rows of 40 bytes, so $8000 + y * 320 + x, and the leftmost pixel of a byte
; is its bit 0.
;
; A tile is 16 bytes: the 8 pixel rows of plane I, then of plane II, each byte with
; its left pixel in bit 0 (TILE_FLAG_LSB_LEFT in the caps). The art table, the run's
; ids and the variables here have to be outside $8000-$9FFF while the video RAM is
; paged in, as the console assumes. Interrupts are off for the draw.
;
; run:      hl = n ids (words), a = n (1..255), c = x of the first, b = y
; draw:     de = id, c = x, b = y
; draw_art: hl = 16 bytes of art (outside $8000-$9FFF, in the same format), c = x, b = y: any tile

    MODULE  mz800_tile_draw

    SECTION code_tile
    PUBLIC  __mz800_tile_draw
    PUBLIC  __mz800_tile_run
    PUBLIC  __mz800_tile_draw_art

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  l_push_di
    EXTERN  l_pop_ei

    defc    PORT_WF = $CC
    defc    PORT_VRAM_IN = $E0
    defc    PORT_VRAM_OUT = $E1

__mz800_tile_draw:
    ld      (one_id),de
    ld      hl,one_id
    ld      a,1

__mz800_tile_run:
    ld      (r_ids),hl
    ld      (r_n),a
    xor     a
    ld      (r_raw),a
    jr      setup

; Draw a tile from its art now, with no id: hl = the 16 bytes (plane I's eight rows, then plane II's, the left pixel in bit 0), c = x, b = y.
; For what the program makes up as it goes (a cell in a colour, an icon).
__mz800_tile_draw_art:
    ld      (r_art),hl
    ld      a,1
    ld      (r_raw),a
    ld      (r_n),a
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
    in      a,(PORT_VRAM_IN)    ; the video RAM in
cell:
    ld      a,(r_raw)
    and     a
    ld      de,(r_art)
    jr      nz,have             ; the art is where it was given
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
    jp      c,next              ; below the registered ids
    push    hl
    ld      de,(__tile_nat_n)
    sbc     hl,de               ; carry set when the index is below n
    pop     hl
    jp      nc,next             ; not defined: draw nothing
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 16
    ld      de,(__tile_nat_art)
    add     hl,de
    ex      de,hl               ; de = the tile
have:
    ld      bc,40               ; from a pixel row to the next
    ld      a,1
    out     (PORT_WF),a         ; plane I
    ld      hl,(r_dest)
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ld      a,(de)
    inc     de
    ld      (hl),a
    ld      a,2
    out     (PORT_WF),a         ; plane II
    ld      hl,(r_dest)
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ld      a,(de)
    inc     de
    ld      (hl),a
    add     hl,bc
    ld      a,(de)
    inc     de
    ld      (hl),a
next:
    ld      hl,(r_dest)
    inc     hl
    ld      (r_dest),hl
    ld      hl,r_n
    dec     (hl)
    jp      nz,cell
    in      a,(PORT_VRAM_OUT)   ; the video RAM out again
    call    l_pop_ei
    ret

    SECTION bss_tile

r_ids:      defw    0
r_dest:     defw    0
r_n:        defb    0
r_raw:      defb    0           ; 1: draw the art at r_art, not the tile of an id
r_art:      defw    0
one_id:     defw    0
