; Tile backend for the Pasopia 7's graphics mode (fine graph, wide: 320 x 200 in 8
; colours, 40 x 25 cells).
;
; The screen is three 1 bit planes (blue, red, green: colour bits 0, 1, 2) of video
; RAM that is not in the Z80's memory but is mapped over $8000-$BFFF by bit 2 of
; the memory control port; the plane register ($0C) chooses the plane a write goes
; to ($11 blue, $22 red, $44 green), and a write to the green plane stores the
; attribute from port B, which has to be $08 ("dot mode": the scan line is the
; planes, not text). The 6845 shows a cell as 8 contiguous bytes in each plane,
; the cell of row y and column x at (y * 40 + x) * 8, so a plane of a tile is one
; block of 8 bytes, copied as it is: nothing is doubled.
;
; A tile is 24 bytes: the 8 pixel rows of plane 0 (blue), then of plane 1 (red),
; then of plane 2 (green); bit 7 is the left pixel. The window hides the RAM at
; $8000-$BFFF, so the art table, the run's ids and the variables here have to be
; outside it while it is open, as does the stack (as the text console assumes).
; Interrupts are off for the draw (the crt turns them on with IM 1).
;
; run:  hl = n ids (words), a = n (1..255), c = x of the first, b = y
; draw: de = id, c = x, b = y

    MODULE  pasopia7_tile_draw

    SECTION code_clib
    PUBLIC  __pasopia7_tile_draw
    PUBLIC  __pasopia7_tile_run

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __pasopia_page
    EXTERN  l_push_di
    EXTERN  l_pop_ei

    INCLUDE "target/pasopia7/def/pasopia7.h"

    defc    PL_B = $11
    defc    PL_R = $22
    defc    PL_G = $44
    defc    DOT_MODE = $08
    defc    WIN = $8000

__pasopia7_tile_draw:
    ld      (one_id),de
    ld      hl,one_id
    ld      a,1

__pasopia7_tile_run:
    ld      (r_ids),hl
    ld      (r_n),a
    ; dest = WIN + (y * 40 + x) * 8
    ld      a,b
    add     a,a
    add     a,a
    add     a,b                 ; y * 5
    ld      l,a
    ld      h,0
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; y * 40
    ld      b,0
    add     hl,bc               ; + x
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 8
    ld      de,WIN
    add     hl,de
    ld      (r_dest),hl
    call    l_push_di
    ld      a,(__pasopia_page)
    or      4                   ; the video RAM in
    out     (MEM_MODE),a
    ld      a,DOT_MODE          ; the attribute the green plane's write stores
    out     (DISP_CTRL),a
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
    add     hl,de               ; hl = the tile
    ld      de,(r_dest)
    ld      a,PL_B              ; blue
    out     (VRAM_PLANE),a
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ld      de,(r_dest)
    ld      a,PL_R              ; red
    out     (VRAM_PLANE),a
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ld      de,(r_dest)
    ld      a,PL_G              ; green
    out     (VRAM_PLANE),a
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
next:
    ld      hl,(r_dest)
    ld      de,8
    add     hl,de
    ld      (r_dest),hl
    ld      hl,r_n
    dec     (hl)
    jp      nz,cell
    ld      a,(__pasopia_page)
    out     (MEM_MODE),a        ; the RAM again
    call    l_pop_ei
    ret

    SECTION bss_clib

r_ids:      defw    0
r_dest:     defw    0
r_n:        defb    0
one_id:     defw    0
