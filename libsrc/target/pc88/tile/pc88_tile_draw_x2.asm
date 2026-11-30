; Tile backend for the PC-8801's graphics mode with every pixel doubled across: a
; cell is 16 x 8 hardware pixels, two bytes by eight rows, 40 columns by 25 rows
; (the pixels are twice as tall as they are wide, so an 8 x 8 tile is square when
; doubled). The other backend (pc88_tile_draw.asm) is the 80 column mode, one byte a
; cell. Three 1 bit planes (blue, red, green: colour bits 0, 1, 2), 80 bytes to a
; pixel row, 200 rows, paged over $C000-$FFFF one plane at a time by writing port
; $5C (blue), $5D (red) or $5E (green), and port $5F to get the RAM back; a cell is at
; $C000 + y * 640 + x * 2, the rows 80 bytes apart in each plane. The V2's expanded
; graphics RAM and ALU are left as the console leaves them (off).
;
; A tile is 24 bytes: the 8 pixel rows of plane 0 (blue), then of plane 1 (red),
; then of plane 2 (green); bit 7 is the left pixel; each is drawn twice across.
; The art table and the doubling table are read while a plane is paged in, so
; they are below $C000; the variables here are in the code (low RAM), and the
; tile engine's variables and the ids of a run are read with the RAM in (it is
; paged back for each cell), so they can be anywhere. Interrupts are off for the
; draw.
;
; The doubling is a table of 512 bytes on a 256 byte boundary, built when the
; backend is installed (__pc88_tile_dbl_init): the left byte for each art byte,
; then the right. Its place is __tile_double_table (pc88_tile_double_table.asm): by
; default 767 bytes of bss_tile, which has to be below $C000; a program that has
; its own address for it says so with -pragma-export:__tile_double_table=$B100
; (256 byte aligned, 512 bytes), which keeps the library's area out of the program.
;
; run:      hl = n ids (words), a = n (1..255), c = x of the first, b = y
; draw:     de = id, c = x, b = y
; draw_art: hl = 24 bytes of art (below $C000), c = x, b = y: any tile

    MODULE  pc88_tile_draw_x2

    SECTION code_tile
    PUBLIC  __pc88_tile_draw_x2
    PUBLIC  __pc88_tile_run_x2
    PUBLIC  __pc88_tile_draw_art_x2
    PUBLIC  __pc88_tile_dbl_init

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __tile_double_table
    EXTERN  l_push_di
    EXTERN  l_pop_ei

    defc    PORT_BLUE = $5C
    defc    PORT_RED = $5D
    defc    PORT_GREEN = $5E
    defc    PORT_RAM = $5F
    defc    DISPLAY = $C000

__pc88_tile_draw_x2:
    ld      (one_id),de
    ld      hl,one_id
    ld      a,1

__pc88_tile_run_x2:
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
__pc88_tile_draw_art_x2:
    ld      (r_art),hl
    ld      a,1
    ld      (r_raw),a
    ld      (r_n),a
setup:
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
    out     (PORT_RAM),a        ; the RAM (the previous cell left a plane paged in)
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
    ex      de,hl               ; de = the tile (below $C000: read in place)
    ld      a,(r_page)
    ld      b,a
    out     (PORT_BLUE),a       ; blue
    ld      hl,(r_dest)
    call    plane
    out     (PORT_RED),a        ; red
    ld      hl,(r_dest)
    call    plane
    out     (PORT_GREEN),a      ; green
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
    out     (PORT_RAM),a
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

__pc88_tile_dbl_init:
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
r_first:    defw    0           ; the registered ids and their art
r_count:    defw    0
r_art:      defw    0
one_id:     defw    0
