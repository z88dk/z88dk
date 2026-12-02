; Tile backend for the Multi 8's graphics mode: three 1 bit planes (blue, red,
; green: colour bit 0, 1, 2), 80 bytes to a pixel row, 200 rows, which the
; hardware pages over $8000-$BFFF one plane (or several) at a time through
; port $2A. The pixels are twice as tall as they are wide, so a tile's pixels
; are each drawn twice across: a cell is 16 x 8 hardware pixels, two bytes by
; eight rows, 40 columns by 25 rows, at $8000 + y * 640 + x * 2.
;
; A tile is 24 bytes: the 8 pixel rows of plane 0 (blue), then of plane 1
; (red), then of plane 2 (green); bit 7 is the left pixel. Nothing in
; $8000-$BFFF can be read while a plane is paged in, so the routines here keep
; their variables in the code (low RAM) and copy a tile that is in the window to a
; buffer there with the planes paged out (art outside the window is read in place): the art table, the run's ids and the tile engine's own
; variables can be anywhere (above $8000 included). Interrupts are off for the
; draw.
;
; The doubling is a table of 512 bytes on a 256 byte boundary, built when the
; backend is selected: the left byte for each art byte, then the right. It is
; read while a plane is paged in, so it has to be below $8000 or above $BFFF.
; Its place is __tile_double_table (multi8_tile_double_table.asm): by
; default 767 bytes of bss_clib, and a program that has its own address for it
; says so with -pragma-export:__tile_double_table=0xF800 (256 byte
; aligned, 512 bytes), which keeps the library's area out of the program.
;
; run:  hl = n ids (words), a = n (1..255), c = x of the first, b = y
; draw: de = id, c = x, b = y

    MODULE  multi8_tile_draw

    SECTION code_tile
    PUBLIC  __multi8_tile_draw
    PUBLIC  __multi8_tile_run
    PUBLIC  __multi8_tile_draw_art
    PUBLIC  __multi8_tile_glyph
    PUBLIC  __multi8_tile_dbl_init

    EXTERN  asm_tile_compose_planar3
    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __tile_double_table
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
    xor     a
    ld      (r_raw),a
    ; the registered ids and their art, copied while the RAM is in: they may be
    ; above $8000, which is not readable once a plane is paged in
    ld      hl,(__tile_nat_first)
    ld      (r_first),hl
    ld      hl,(__tile_nat_n)
    ld      (r_count),hl
    ld      hl,(__tile_nat_art)
    ld      (r_art),hl
    jr      setup

; Draw a tile from its art now, with no id and nothing remembered: hl = the 24
; bytes (the three planes), c = x, b = y. For what the program makes up as it
; goes (a cursor, an icon, a character in a colour), which is not one of the
; registered tiles; the same drawing as the others, with the same limits (a
; tile engine's shadow, if there is one, is the caller's to forget).
__multi8_tile_draw_art:
    ld      (r_art),hl
    ld      a,1
    ld      (r_raw),a
    ld      (r_n),a
setup:
    ; the paging ports, which may be above $8000 as well
    ld      a,(__vram_in)
    ld      (r_in),a
    ld      a,(__vram_out)
    ld      (r_out),a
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
    ld      a,(r_out)           ; the previous cell left a plane paged in
    out     (PORT_MEM),a
    ld      a,(r_raw)
    and     a
    ld      hl,(r_art)
    jr      nz,copy             ; the art is where it was given
    ld      hl,(r_ids)
    ld      e,(hl)
    inc     hl
    ld      d,(hl)
    inc     hl
    ld      (r_ids),hl
    ld      hl,(r_first)
    ex      de,hl               ; hl = the id, de = the first registered
    or      a
    sbc     hl,de               ; hl = the index
    jr      c,next              ; below the registered ids
    push    hl
    ld      de,(r_count)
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
    ld      de,(r_art)
    add     hl,de
copy:
    ld      a,h                 ; art inside the window ($8000-$BFFF) is hidden while a plane is in: copy it to the buffer;
    sub     $80                 ; art outside it (a cell made up in the RAM below, say) is read where it is
    cp      $40
    jr      nc,inplace
    ld      de,tile_buf
    ld      bc,24
    ldir                        ; the tile, where it can be read with a plane in
    ld      de,tile_buf
    jr      planes
inplace:
    ex      de,hl
planes:
    ld      a,(r_page)
    ld      b,a
    ld      a,(r_in)
    or      @00000110           ; blue
    out     (PORT_MEM),a
    ld      hl,(r_dest)
    call    plane
    ld      a,(r_in)
    or      @00000101           ; red
    out     (PORT_MEM),a
    ld      hl,(r_dest)
    call    plane
    ld      a,(r_in)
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
    jp      nz,cell
    ld      a,(r_out)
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

; A character: hl = its 8 bytes of font, c = x, b = y, a = the attribute (ink in bits 0-2, paper bits 3-5): made into the three planes in tile_buf
; (low RAM, where the draw reads it with a plane paged in), and drawn as any other art.
__multi8_tile_glyph:
    push    bc                  ; x and y
    ld      de,tile_buf
    call    asm_tile_compose_planar3
    pop     bc
    ld      hl,tile_buf
    jp      __multi8_tile_draw_art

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
    ld      hl,__tile_double_table + 255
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

    ; the variables are in the code (low RAM), as the planes hide $8000-$BFFF
dbl_page:   defb    0           ; the table's page, 0 until it is built
r_ids:      defw    0
r_dest:     defw    0
r_n:        defb    0
r_raw:      defb    0           ; 1: draw the art at r_art, not the tile of an id
r_page:     defb    0
r_in:       defb    0           ; __vram_in and __vram_out, as they were when the run started
r_out:      defb    0
r_first:    defw    0           ; the registered ids and their art
r_count:    defw    0
r_art:      defw    0
one_id:     defw    0
tile_buf:   defs    24          ; the tile being drawn
