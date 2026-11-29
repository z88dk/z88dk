; Tile backend for the Multi 8's graphics mode: three 1 bit planes (blue, red,
; green: colour bit 0, 1, 2), 80 bytes to a pixel row, 200 rows, which the
; hardware pages over $8000-$BFFF one plane (or several) at a time through
; port $2A. The pixels are twice as tall as they are wide, so a tile's pixels
; are each drawn twice across: a cell is 16 x 8 hardware pixels, two bytes by
; eight rows, 40 columns by 25 rows, at $8000 + y * 640 + x * 2.
;
; A tile is 24 bytes: the 8 pixel rows of plane 0 (blue), then of plane 1
; (red), then of plane 2 (green); bit 7 is the left pixel. The art table, the
; run's ids and the variables here have to be below $8000 while a plane is
; paged in, as nothing in $8000-$BFFF can be read then. Interrupts are off for
; the draw.
;
; The doubling is a table of 512 bytes, built when the backend is selected, on
; a 256 byte boundary: the left byte for each art byte, then the right.
;
; run:  hl = n ids (words), a = n (1..255), c = x of the first, b = y
; draw: de = id, c = x, b = y

    MODULE  multi8_tile_draw

    SECTION code_driver
    PUBLIC  __multi8_tile_draw
    PUBLIC  __multi8_tile_run
    PUBLIC  __multi8_tile_dbl_init

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __vram_in
    EXTERN  __vram_out
    EXTERN  l_push_di
    EXTERN  l_pop_ei

    defc    PORT_MEM = $2A
    defc    DISPLAY = $8000

__multi8_tile_draw:
    ld      (one_id),de
    ld      hl,one_id
    ld      a,1

__multi8_tile_run:
    ld      (r_ids),hl
    ld      (r_n),a
    ; dest = DISPLAY + y * 640 + x * 2
    ld      a,b
    ld      e,a
    add     a,a
    add     a,a
    add     a,e                 ; y * 5
    ld      h,a
    ld      l,0
    srl     h
    rr      l                   ; * 128
    ld      a,c
    add     a,a
    ld      c,a
    ld      b,0
    add     hl,bc
    ld      bc,DISPLAY
    add     hl,bc
    ld      (r_dest),hl
    ld      a,(dbl_page)
    ld      (r_page),a
    call    l_push_di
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
    jr      c,next              ; below the registered ids
    push    hl
    ld      de,(__tile_nat_n)
    sbc     hl,de               ; carry set when the index is below n
    pop     hl
    jr      nc,next             ; not defined: draw nothing
    ld      d,h
    ld      e,l
    add     hl,hl
    add     hl,de               ; * 3
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 24
    ld      de,(__tile_nat_art)
    add     hl,de
    ex      de,hl               ; de = the tile
    ld      a,(r_page)
    ld      b,a
    ld      a,(__vram_in)
    or      @00000110           ; blue
    out     (PORT_MEM),a
    ld      hl,(r_dest)
    call    plane
    ld      a,(__vram_in)
    or      @00000101           ; red
    out     (PORT_MEM),a
    ld      hl,(r_dest)
    call    plane
    ld      a,(__vram_in)
    or      @00000011           ; green
    out     (PORT_MEM),a
    ld      hl,(r_dest)
    call    plane
next:
    ld      hl,(r_dest)
    inc     hl
    inc     hl
    ld      (r_dest),hl
    ld      hl,r_n
    dec     (hl)
    jr      nz,cell
    ld      a,(__vram_out)
    out     (PORT_MEM),a
    call    l_pop_ei
    ret

; One plane of a tile: 8 pixel rows, each art byte doubled to two screen bytes.
; enter: de = the art, hl = the screen, b = the doubling table's page
; exit:  de = past the eight bytes
plane:
    ld      a,(de)
    inc     de
    ld      c,a
    ld      a,(bc)
    ld      (hl),a
    inc     hl
    inc     b
    ld      a,(bc)
    dec     b
    ld      (hl),a
    ld      a,l
    add     a,79
    ld      l,a
    adc     a,h
    sub     l
    ld      h,a
    ld      a,(de)
    inc     de
    ld      c,a
    ld      a,(bc)
    ld      (hl),a
    inc     hl
    inc     b
    ld      a,(bc)
    dec     b
    ld      (hl),a
    ld      a,l
    add     a,79
    ld      l,a
    adc     a,h
    sub     l
    ld      h,a
    ld      a,(de)
    inc     de
    ld      c,a
    ld      a,(bc)
    ld      (hl),a
    inc     hl
    inc     b
    ld      a,(bc)
    dec     b
    ld      (hl),a
    ld      a,l
    add     a,79
    ld      l,a
    adc     a,h
    sub     l
    ld      h,a
    ld      a,(de)
    inc     de
    ld      c,a
    ld      a,(bc)
    ld      (hl),a
    inc     hl
    inc     b
    ld      a,(bc)
    dec     b
    ld      (hl),a
    ld      a,l
    add     a,79
    ld      l,a
    adc     a,h
    sub     l
    ld      h,a
    ld      a,(de)
    inc     de
    ld      c,a
    ld      a,(bc)
    ld      (hl),a
    inc     hl
    inc     b
    ld      a,(bc)
    dec     b
    ld      (hl),a
    ld      a,l
    add     a,79
    ld      l,a
    adc     a,h
    sub     l
    ld      h,a
    ld      a,(de)
    inc     de
    ld      c,a
    ld      a,(bc)
    ld      (hl),a
    inc     hl
    inc     b
    ld      a,(bc)
    dec     b
    ld      (hl),a
    ld      a,l
    add     a,79
    ld      l,a
    adc     a,h
    sub     l
    ld      h,a
    ld      a,(de)
    inc     de
    ld      c,a
    ld      a,(bc)
    ld      (hl),a
    inc     hl
    inc     b
    ld      a,(bc)
    dec     b
    ld      (hl),a
    ld      a,l
    add     a,79
    ld      l,a
    adc     a,h
    sub     l
    ld      h,a
    ld      a,(de)
    inc     de
    ld      c,a
    ld      a,(bc)
    ld      (hl),a
    inc     hl
    inc     b
    ld      a,(bc)
    dec     b
    ld      (hl),a
    ret

; Build the doubling table, once.
; a nibble n (0..15) in a, out: its bits each doubled, so 1010 -> 11001100
dbl4:
    rlca
    rlca
    rlca
    rlca
    ld      e,a
    ld      d,0
    ld      b,4
dbl4_bit:
    sla     e
    sbc     a,a
    and     3
    sla     d
    sla     d
    or      d
    ld      d,a
    djnz    dbl4_bit
    ld      a,d
    ret

__multi8_tile_dbl_init:
    ld      a,(dbl_page)
    and     a
    ret     nz                  ; already built
    ld      hl,dbl_area + 255
    ld      l,0                 ; the first 256 byte boundary in the area
    ld      a,h
    ld      (dbl_page),a
    ld      c,0
dbl_build:
    ld      a,c
    rrca
    rrca
    rrca
    rrca
    and     15
    call    dbl4
    ld      l,c
    ld      (hl),a              ; the left byte for art byte c
    ld      a,c
    and     15
    call    dbl4
    inc     h
    ld      (hl),a              ; the right byte
    dec     h
    inc     c
    jr      nz,dbl_build
    ret

    SECTION bss_clib

dbl_page:   defb    0           ; the table's page, 0 until it is built
dbl_area:   defs    512 + 255
r_ids:      defw    0
r_dest:     defw    0
r_n:        defb    0
r_page:     defb    0
one_id:     defw    0
