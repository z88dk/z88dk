; Pasopia 7 graphics console: "fine graph, wide", 320 x 200 in 8 colours.
;
; The screen is the same 40 x 25 cells of 8 bytes that the text mode uses, but
; with the display mode's graphics bit set and the attribute of each scan line
; saying "dot mode": the planes are then the pixels, blue, red and green, a cell
; 8 contiguous bytes in each (bit 7 the left pixel). The planes are in the video
; RAM, which is mapped over $8000-$BFFF by bit 2 of the memory control port;
; the plane register ($0C) chooses which plane a write goes to and a read looks
; at, and a write to the green plane also stores the attribute (port B, $0D).
; The program and its data have to be outside $8000-$BFFF while that is mapped
; (as the text console assumes); interrupts are off meanwhile.
;
; A glyph row g is drawn in a plane as (g AND (ink XOR paper)) XOR paper, with
; ink and paper that plane's bit of the colour (blue 1, red 2, green 4), or all
; ones or zeros. Inverse swaps ink and paper.
;
; printc: c = x, b = y, a = the character

    MODULE  pasopia7_printc_MODE2

    SECTION code_driver
    PUBLIC  printc_MODE2
    PUBLIC  cls_MODE2
    PUBLIC  scrollup_MODE2
    PUBLIC  vpeek_MODE2
    PUBLIC  init_MODE2

    EXTERN  generic_console_font32
    EXTERN  generic_console_udg32
    EXTERN  generic_console_flags
    EXTERN  __pasopia_page
    EXTERN  __pasopia7_attr
    EXTERN  __pasopia7_paper
    EXTERN  l_push_di
    EXTERN  l_pop_ei

    INCLUDE "target/pasopia7/def/pasopia7.h"

    defc    PL_B = $11                  ; the plane register: blue, red, green
    defc    PL_R = $22
    defc    PL_G = $44
    defc    DOT_MODE = $08              ; the attribute: the scan line is the planes
    defc    WIN = $8000
    defc    COLS = 40

printc_MODE2:
    ld      (g_xy),bc
    ld      l,a
    ld      h,0
    ld      de,(generic_console_font32)
    bit     7,l
    jr      z,not_udg
    res     7,l
    ld      de,(generic_console_udg32)
    inc     d
not_udg:
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,de
    dec     h                           ; -32 characters
    ld      (g_glyph),hl
    ld      a,(__pasopia7_attr)         ; the ink
    and     7
    ld      e,a
    ld      a,(__pasopia7_paper)
    and     7
    ld      d,a
    ld      a,(generic_console_flags)
    rlca                                ; bit 7: inverse
    jr      nc,not_inverse
    ld      a,e
    ld      e,d
    ld      d,a
not_inverse:
    ld      a,e
    ld      (g_ink),a
    ld      a,d
    ld      (g_paper),a
    ; the cell: WIN + (y * 40 + x) * 8
    ld      bc,(g_xy)
    ld      a,b
    add     a,a
    add     a,a
    add     a,b                         ; y * 5
    ld      l,a
    ld      h,0
    add     hl,hl
    add     hl,hl
    add     hl,hl                       ; y * 40
    ld      b,0
    add     hl,bc                       ; + x
    add     hl,hl
    add     hl,hl
    add     hl,hl                       ; * 8
    ld      de,WIN
    add     hl,de
    ld      (g_cell),hl
    call    l_push_di
    ld      a,(__pasopia_page)
    or      4                           ; the video RAM in
    out     (MEM_MODE),a
    ld      a,DOT_MODE                  ; for the attribute the green plane's write stores
    out     (DISP_CTRL),a
    ld      a,PL_B
    ld      c,1
    call    plane
    ld      a,PL_R
    ld      c,2
    call    plane
    ld      a,PL_G
    ld      c,4
    call    plane
    ld      a,(__pasopia_page)
    out     (MEM_MODE),a
    call    l_pop_ei
    ret

; One plane of a glyph into the cell.
; enter: a = the plane register value, c = the plane's colour bit
plane:
    out     (VRAM_PLANE),a
    ld      a,(g_ink)
    and     c
    add     a,255                       ; carry if the plane has ink
    sbc     a,a
    ld      b,a                         ; b = ink mask
    ld      a,(g_paper)
    and     c
    add     a,255
    sbc     a,a                         ; a = paper mask
    ld      c,a
    xor     b
    ld      b,c                         ; b = paper mask (the XOR)
    ld      c,a                         ; c = ink XOR paper (the AND)
    ld      hl,(g_cell)
    ld      de,(g_glyph)
    ld      a,(de)
    inc     de
    and     c
    xor     b
    ld      (hl),a
    inc     hl
    ld      a,(de)
    inc     de
    and     c
    xor     b
    ld      (hl),a
    inc     hl
    ld      a,(de)
    inc     de
    and     c
    xor     b
    ld      (hl),a
    inc     hl
    ld      a,(de)
    inc     de
    and     c
    xor     b
    ld      (hl),a
    inc     hl
    ld      a,(de)
    inc     de
    and     c
    xor     b
    ld      (hl),a
    inc     hl
    ld      a,(de)
    inc     de
    and     c
    xor     b
    ld      (hl),a
    inc     hl
    ld      a,(de)
    inc     de
    and     c
    xor     b
    ld      (hl),a
    inc     hl
    ld      a,(de)
    inc     de
    and     c
    xor     b
    ld      (hl),a
    inc     hl
    ret

; Clear the screen to the paper colour.
cls_MODE2:
    push    bc
    push    de
    push    hl
    call    l_push_di
    ld      a,(__pasopia_page)
    or      4
    out     (MEM_MODE),a
    ld      a,DOT_MODE
    out     (DISP_CTRL),a
    ld      a,PL_B
    ld      c,1
    call    fill_plane
    ld      a,PL_R
    ld      c,2
    call    fill_plane
    ld      a,PL_G
    ld      c,4
    call    fill_plane
    ld      a,(__pasopia_page)
    out     (MEM_MODE),a
    call    l_pop_ei
    pop     hl
    pop     de
    pop     bc
    ret

; the whole plane to the paper's bit
fill_plane:
    out     (VRAM_PLANE),a
    ld      a,(__pasopia7_paper)
    and     c
    add     a,255
    sbc     a,a
    ld      hl,WIN
    ld      de,WIN+1
    ld      bc,COLS*25*8-1
    ld      (hl),a
    ldir
    ret

; Scroll the screen up a line and clear the bottom line to the paper colour.
scrollup_MODE2:
    push    bc
    push    de
    push    hl
    call    l_push_di
    ld      a,(__pasopia_page)
    or      4
    out     (MEM_MODE),a
    ld      a,DOT_MODE
    out     (DISP_CTRL),a
    ld      a,PL_B
    ld      c,1
    call    scroll_plane
    ld      a,PL_R
    ld      c,2
    call    scroll_plane
    ld      a,PL_G
    ld      c,4
    call    scroll_plane
    ld      a,(__pasopia_page)
    out     (MEM_MODE),a
    call    l_pop_ei
    pop     hl
    pop     de
    pop     bc
    ret

scroll_plane:
    out     (VRAM_PLANE),a              ; reads and writes this plane
    ld      a,(__pasopia7_paper)
    and     c
    add     a,255
    sbc     a,a                         ; the paper's bit of this plane, for the bottom line
    push    af
    ld      hl,WIN+COLS*8
    ld      de,WIN
    ld      bc,COLS*24*8
    ldir
    ex      de,hl                       ; hl = the bottom line now
    pop     af
    ld      (hl),a
    ld      d,h
    ld      e,l
    inc     de
    ld      bc,COLS*8-1
    ldir
    ret

; The character at a cell is not recovered from the pixels: not found
vpeek_MODE2:
    scf
    ret

; Set the hardware up for the graphics mode: the colour palette (the colour of
; index i is i & 7: blue 1, red 2, green 4) and the attribute.
init_MODE2:
    push    bc
    push    hl
    call    l_push_di
    ld      a,$80
    out     (CTL_PORT),a                ; 8255 #1: all outputs, all zero
    ld      a,$04
    out     (VIDEO_MISC),a              ; palette select
    xor     a
    out     (VRAM_PLANE),a              ; plane register 0: a write is a palette write
    ld      a,(__pasopia_page)
    or      4
    out     (MEM_MODE),a
    ld      hl,WIN
    ld      b,16
    xor     a
pal:
    ld      c,a
    and     7
    ld      (hl),a
    inc     hl
    ld      a,c
    inc     a
    djnz    pal
    ld      a,(__pasopia_page)
    out     (MEM_MODE),a
    xor     a
    out     (VIDEO_MISC),a              ; palette select off
    ld      a,DOT_MODE
    out     (DISP_CTRL),a
    call    l_pop_ei
    pop     hl
    pop     bc
    ret

    SECTION bss_clib

g_xy:       defw    0
g_glyph:    defw    0
g_cell:     defw    0
g_ink:      defb    0
g_paper:    defb    0
