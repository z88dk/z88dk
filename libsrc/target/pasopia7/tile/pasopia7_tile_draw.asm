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
; Where the art is
;
;   in the RAM     (the table of tile_art_table is outside $8000-$BFFF): 24 bytes a
;                  tile, the 8 pixel rows of plane 0 (blue), then of plane 1 (red),
;                  then of plane 2 (green); bit 7 is the left pixel.
;   in the video   (the table is inside $8000-$BFFF, which as RAM is hidden while
;   RAM            the video RAM is in): the art is already in the video RAM, as
;                  8 bytes a plane at the same address in each plane, the tile n of
;                  the table at table + 8 * (n - first); a plane of the screen has
;                  8384 bytes beyond the 8000 it shows, which is where the art goes
;                  (the window offset $2000, the address $A000). A cell is drawn by
;                  copying inside the video RAM, with no copy of the art in the RAM
;                  at all. tile_define uploads a tile's 24 bytes there (its art in
;                  the RAM, outside the window), and a program that loads the art
;                  into the video RAM itself registers it and does not define it.
;
; The window hides the RAM at $8000-$BFFF, so what is read while it is open is
; below $8000 or above $BFFF: the variables here are in the code (low RAM), the
; tile engine's variables and the ids of a run are copied or read with the window
; shut (it is shut and opened for each cell), so they, and the program's data, can
; be anywhere. The stack must be outside it (as the text console assumes).
; Interrupts are off for the draw (the crt turns them on with IM 1).
;
; run:      hl = n ids (words), a = n (1..255), c = x of the first, b = y
; draw:     de = id, c = x, b = y
; draw_art: hl = 24 bytes in the RAM (outside the window), c = x, b = y: any tile
; define:   hl = 24 bytes a tile in the RAM, de = first id, bc = n

    MODULE  pasopia7_tile_draw

    SECTION code_tile
    PUBLIC  __pasopia7_tile_draw
    PUBLIC  __pasopia7_tile_run
    PUBLIC  __pasopia7_tile_draw_art
    PUBLIC  __pasopia7_tile_define

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __tile_nat_stride
    EXTERN  __tile_nat_define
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
    xor     a
    ld      (r_raw),a
    ; the registered ids and their art: copied while the RAM is in, as they may
    ; be inside the window
    ld      hl,(__tile_nat_first)
    ld      (r_first),hl
    ld      hl,(__tile_nat_n)
    ld      (r_count),hl
    ld      hl,(__tile_nat_art)
    ld      (r_art),hl
    ld      a,(__tile_nat_stride)
    ld      (r_stride),a
    jr      setup

__pasopia7_tile_draw_art:
    ld      (r_art),hl
    ld      a,1
    ld      (r_raw),a
    ld      (r_n),a
setup:
    ld      a,(__pasopia_page)
    ld      (r_page),a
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
cell:
    ld      a,(r_page)          ; the RAM (the previous cell left the window open)
    out     (MEM_MODE),a
    ld      a,(r_raw)
    and     a
    ld      hl,(r_art)
    jr      nz,have             ; the art is where it was given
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
    jp      c,next              ; below the registered ids
    push    hl
    ld      de,(r_count)
    sbc     hl,de               ; carry set when the index is below n
    pop     hl
    jp      nc,next             ; not defined: draw nothing
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 8
    ld      a,(r_stride)
    cp      24
    jr      nz,stride8
    ld      d,h
    ld      e,l
    add     hl,hl
    add     hl,de               ; * 24
stride8:
    ld      de,(r_art)
    add     hl,de               ; hl = the tile
have:
    ld      a,(r_page)
    or      4                   ; the video RAM in
    out     (MEM_MODE),a
    ld      a,DOT_MODE          ; the attribute the green plane's write stores
    out     (DISP_CTRL),a
    ld      a,(r_raw)
    and     a
    jr      nz,from_ram
    ld      a,(r_stride)
    cp      24
    jr      nz,from_vram
from_ram:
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
    jr      next
from_vram:                      ; the tile's 8 bytes in each plane, copied inside it
    ld      (r_src),hl
    ld      de,(r_dest)
    ld      a,PL_B
    out     (VRAM_PLANE),a
    ld      bc,8
    ldir
    ld      hl,(r_src)
    ld      de,(r_dest)
    ld      a,PL_R
    out     (VRAM_PLANE),a
    ld      bc,8
    ldir
    ld      hl,(r_src)
    ld      de,(r_dest)
    ld      a,PL_G
    out     (VRAM_PLANE),a
    ld      bc,8
    ldir
next:
    ld      hl,(r_dest)
    ld      de,8
    add     hl,de
    ld      (r_dest),hl
    ld      hl,r_n
    dec     (hl)
    jp      nz,cell
    ld      a,(r_page)
    out     (MEM_MODE),a        ; the RAM again
    call    l_pop_ei
    ret

; Define tiles. Art in the RAM: the generic copy into the table. Art in the video RAM: each tile's three planes are uploaded to the
; atlas.
__pasopia7_tile_define:
    ld      a,(__tile_nat_stride)
    cp      24
    jp      z,__tile_nat_define
    ld      a,b
    or      c
    ret     z
    ld      (d_id),de
    ld      (d_n),bc
    ld      a,(__pasopia_page)
    ld      (r_page),a
    ld      de,(__tile_nat_first)
    ld      (r_first),de
    ld      de,(__tile_nat_n)
    ld      (r_count),de
    ld      de,(__tile_nat_art)
    ld      (r_art),de
    call    l_push_di
d_loop:
    push    hl                  ; the tile's art
    ld      hl,(d_id)
    ld      de,(r_first)
    or      a
    sbc     hl,de               ; the index
    jr      c,d_skip
    push    hl
    ld      de,(r_count)
    sbc     hl,de
    pop     hl
    jr      nc,d_skip
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 8
    ld      de,(r_art)
    add     hl,de
    ld      (d_dest),hl
    pop     hl
    ld      a,(r_page)
    or      4
    out     (MEM_MODE),a
    ld      a,DOT_MODE
    out     (DISP_CTRL),a
    ld      de,(d_dest)
    ld      a,PL_B
    out     (VRAM_PLANE),a
    ld      bc,8
    ldir
    ld      de,(d_dest)
    ld      a,PL_R
    out     (VRAM_PLANE),a
    ld      bc,8
    ldir
    ld      de,(d_dest)
    ld      a,PL_G
    out     (VRAM_PLANE),a
    ld      bc,8
    ldir
    ld      a,(r_page)
    out     (MEM_MODE),a
    jr      d_next
d_skip:
    pop     hl
    ld      de,24
    add     hl,de
d_next:
    ld      de,(d_id)
    inc     de
    ld      (d_id),de
    ld      de,(d_n)
    dec     de
    ld      (d_n),de
    ld      a,d
    or      e
    jr      nz,d_loop
    call    l_pop_ei
    ret

    ; the variables are in the code (low RAM), as the window hides $8000-$BFFF
r_ids:      defw    0
r_dest:     defw    0
r_src:      defw    0
r_n:        defb    0
r_raw:      defb    0           ; 1: draw the art at r_art, not the tile of an id
r_page:     defb    0           ; __pasopia_page, as it was when the call started
r_stride:   defb    0
r_first:    defw    0           ; the registered ids and their art
r_count:    defw    0
r_art:      defw    0
one_id:     defw    0
d_id:       defw    0
d_n:        defw    0
d_dest:     defw    0
