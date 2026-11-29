; Tile backend for the MC6847's hires mode: 256 x 192, 1 bit a pixel, bit 7 on
; the left, 32 bytes a pixel row. A tile is 8 bytes, one a pixel row, and a cell
; is at DISPLAY + y * 256 + x with its rows 32 bytes apart. There is no
; attribute: the screen has the one ink and paper the console set for it, so
; this is TILE_MONO.
;
; run:  hl = n ids (words), a = n (1..255), c = x of the first, b = y
; draw: de = id, c = x, b = y
;
; The MC-1000 has to switch its video RAM over to the Z80 to write it (port $80
; bit 0), as the console does, which is done once for a run, with interrupts off.
; The SPC-1000 reaches its video through I/O: mc6847_tile_draw_io.asm.

    MODULE  mc6847_tile_draw

    INCLUDE "classic/video/mc6847/mc6847.inc"

IF MC6847_HAS_HIRES & !MC6847_IOSPACE

    SECTION code_driver
    PUBLIC  __mc6847_tile_draw
    PUBLIC  __mc6847_tile_run

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
  IF FORmc1000
    EXTERN  __mc6847_modeval
    EXTERN  l_push_di
    EXTERN  l_pop_ei
  ENDIF

__mc6847_tile_draw:
    ld      (one_id),de
    ld      hl,one_id
    ld      a,1

__mc6847_tile_run:
    ld      (r_ids),hl
    ld      (r_n),a
    GETSCREENADDRESS
    ld      a,h
    add     a,b                 ; + y * 256
    ld      h,a
    ld      b,0
    add     hl,bc               ; + x
    ld      (r_dest),hl
  IF FORmc1000
    call    l_push_di
    ld      a,(__mc6847_modeval)
    res     0,a
    out     ($80),a             ; VRAM -> Z80
  ENDIF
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
    ex      de,hl               ; de = the tile
    ld      hl,(r_dest)
    ld      bc,32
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
    jr      nz,cell
  IF FORmc1000
    ld      a,(__mc6847_modeval)
    set     0,a
    out     ($80),a             ; VRAM -> chip
    call    l_pop_ei
  ENDIF
    ret

    SECTION bss_clib

r_ids:      defw    0
r_dest:     defw    0
r_n:        defb    0
one_id:     defw    0

ENDIF
