; Tile backend for the PC-8801's graphics mode: three 1 bit planes (blue, red,
; green: colour bits 0, 1, 2), 80 bytes to a pixel row, 200 rows, paged over
; $C000-$FFFF one plane at a time by writing port $5C (blue), $5D (red) or $5E
; (green), and port $5F to get the RAM back. The pixels are square enough that
; nothing is doubled: a cell is one byte by eight rows, 80 columns by 25 rows, at
; $C000 + y * 640 + x, the rows 80 bytes apart in each plane.
;
; A tile is 24 bytes: the 8 pixel rows of plane 0 (blue), then of plane 1 (red),
; then of plane 2 (green); bit 7 is the left pixel. The art table, the run's ids
; and the variables here have to be below $C000 while a plane is paged in. The
; V2's expanded graphics RAM and ALU are left as the console leaves them (off).
; Interrupts are off for the draw.
;
; run:  hl = n ids (words), a = n (1..255), c = x of the first, b = y
; draw: de = id, c = x, b = y

    MODULE  pc88_tile_draw

    SECTION code_tile
    PUBLIC  __pc88_tile_draw
    PUBLIC  __pc88_tile_run

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  l_push_di
    EXTERN  l_pop_ei

    defc    PORT_BLUE = $5C
    defc    PORT_RED = $5D
    defc    PORT_GREEN = $5E
    defc    PORT_RAM = $5F
    defc    DISPLAY = $C000

__pc88_tile_draw:
    ld      (one_id),de
    ld      hl,one_id
    ld      a,1

__pc88_tile_run:
    ld      (r_ids),hl
    ld      (r_n),a
    ; dest = DISPLAY + y * 640 + x
    ld      a,b
    ld      e,a
    add     a,a
    add     a,a
    add     a,e                 ; y * 5
    ld      h,a
    ld      l,0
    srl     h
    rr      l                   ; * 128
    ld      b,0
    add     hl,bc               ; + x
    ld      bc,DISPLAY
    add     hl,bc
    ld      (r_dest),hl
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
    jp      c,next              ; below the registered ids
    push    hl
    ld      de,(__tile_nat_n)
    sbc     hl,de               ; carry set when the index is below n
    pop     hl
    jp      nc,next             ; not defined: draw nothing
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
    ld      bc,80               ; from a pixel row to the next
    out     (PORT_BLUE),a          ; blue
    ld      hl,(r_dest)
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    out     (PORT_RED),a          ; red
    ld      hl,(r_dest)
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    out     (PORT_GREEN),a          ; green
    ld      hl,(r_dest)
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
    add     hl,bc
    ld      a,(de)
    ld      (hl),a
    inc     de
next:
    ld      hl,(r_dest)
    inc     hl
    ld      (r_dest),hl
    ld      hl,r_n
    dec     (hl)
    jp      nz,cell
    out     (PORT_RAM),a        ; the RAM under the planes again
    call    l_pop_ei
    ret

    SECTION bss_tile

r_ids:      defw    0
r_dest:     defw    0
r_n:        defb    0
one_id:     defw    0
