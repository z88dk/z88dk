
; PK-8000 console driver: mode 2, the 256x192 graphics screen
;
; The text is drawn into the bitmap, 32x24 characters of 8x8 pixels.
;
; The graphics mode is laid out like the TMS9918 graphics II mode, in
; three blocks of 2k (one per 64 pixel rows). With the name table filled
; with 0..255 in each block every character cell has its own pattern and
; colour bytes:
;
;   $0000 - $17ff   Pattern table, cell (cx,cy) is at (cy << 8) | (cx << 3)
;   $1800 - $1aff   Name table
;   $2000 - $37ff   Colour table (same layout as the pattern table)
;                   a set pixel is the ink in the low nibble, a clear
;                   pixel is the paper in the high nibble
;   $3800 - $3fff   Font
;
; All of this is underneath the ROM: writes reach the RAM, but reads return
; the ROM so to read it we page the RAM in (see generic_console.asm)

    SECTION code_clib

    PUBLIC  __pk8000_gfx_init
    PUBLIC  __pk8000_gfx_cls
    PUBLIC  __pk8000_gfx_printc
    PUBLIC  __pk8000_gfx_vpeek
    PUBLIC  __pk8000_gfx_scrollup
    EXTERN  __pk8000_colour

    defc    PK8000_BANK_ROM = $fc
    defc    PK8000_BANK_RAM = $ff

    defc    GFX_PATTERN = $0000
    defc    GFX_NAMES = $1800
    defc    GFX_COLOUR = $2000
    defc    GFX_END = $3800
    defc    GFX_FONT = $3800

; Fill the name table with 0..255 in each of the three blocks
; Writes only, so no paging needed
__pk8000_gfx_init:
    ld      hl, GFX_NAMES
    ld      c, 3
gfx_init_1:
    ld      b, 0
gfx_init_2:
    ld      (hl), b
    inc     hl
    inc     b
    jp      nz, gfx_init_2
    dec     c
    jp      nz, gfx_init_1
    ret

; Clear the screen: clear pixels and set the colour of everything to the
; current ink and paper
; Writes only, we fill using the stack as that's much quicker
__pk8000_gfx_cls:
    di
    ld      hl, GFX_NAMES               ; End of the pattern table
    ld      de, 0
    ld      bc, (GFX_NAMES - GFX_PATTERN) / 16
    call    fill_stack
    ld      a, (__pk8000_colour)
    ld      d, a
    ld      e, a
    ld      hl, GFX_END                 ; End of the colour table
    ld      bc, (GFX_END - GFX_COLOUR) / 16
; Fall into fill_stack

; Fill memory downwards from the end address, with interrupts disabled
; Entry: hl = end address (exclusive)
;        de = fill word (d = e = the byte to fill with)
;        bc = number of blocks of 16 bytes
fill_stack:
    push    hl
    ld      hl, 2                       ; SP before the push above
    add     hl, sp
    ld      (fill_sp), hl
    pop     hl
    ld      sp, hl
fill_loop:
    push    de
    push    de
    push    de
    push    de
    push    de
    push    de
    push    de
    push    de
    dec     bc
    ld      a, b
    or      c
    jp      nz, fill_loop
    ld      hl, (fill_sp)
    ld      sp, hl
    ret

; c = x
; b = y
; d = character to print
__pk8000_gfx_printc:
    ld      l, d                        ; Source in the font
    ld      h, 0
    add     hl, hl
    add     hl, hl
    add     hl, hl
    ld      de, GFX_FONT
    add     hl, de
    push    hl
    ld      a, c                        ; Destination in the pattern table
    rlca
    rlca
    rlca
    and     $f8
    ld      l, a
    ld      h, b
    pop     de
    di
    ld      a, PK8000_BANK_RAM          ; The font is read from the RAM
    out     ($80), a
    ld      b, 8
gfx_printc_1:
    ld      a, (de)
    ld      (hl), a
    inc     de
    inc     hl
    dec     b
    jp      nz, gfx_printc_1
    ld      a, PK8000_BANK_ROM
    out     ($80), a
    ld      de, GFX_COLOUR - 8          ; Back to the start of the cell
    add     hl, de                      ; and into the colour table
    ld      a, (__pk8000_colour)
    ld      b, 8
gfx_printc_2:
    ld      (hl), a
    inc     hl
    dec     b
    jp      nz, gfx_printc_2
    ret

; Find the character that matches the pattern of the cell
; Entry: c = x
;        b = y
; Exit:  nc, a = character
;        c = not found
__pk8000_gfx_vpeek:
    ld      a, c
    rlca
    rlca
    rlca
    and     $f8
    ld      l, a
    ld      h, b
    push    hl                          ; The pattern for this cell
    di
    ld      a, PK8000_BANK_RAM
    out     ($80), a
    ld      c, 32
gfx_vpeek_1:
    ld      l, c                        ; de = this character in the font
    ld      h, 0
    add     hl, hl
    add     hl, hl
    add     hl, hl
    ld      de, GFX_FONT
    add     hl, de
    ex      de, hl
    pop     hl
    push    hl
    ld      b, 8
gfx_vpeek_2:
    ld      a, (de)
    cp      (hl)
    jp      nz, gfx_vpeek_3
    inc     de
    inc     hl
    dec     b
    jp      nz, gfx_vpeek_2
    pop     hl
    ld      a, PK8000_BANK_ROM
    out     ($80), a
    ld      a, c
    and     a                           ; nc
    ret
gfx_vpeek_3:
    inc     c
    jp      nz, gfx_vpeek_1
    pop     hl
    ld      a, PK8000_BANK_ROM
    out     ($80), a
    scf
    ret

; Move everything up a character row (256 bytes in the tables) and clear the
; bottom row
__pk8000_gfx_scrollup:
    push    de
    push    bc
    di
    ld      a, PK8000_BANK_RAM
    out     ($80), a
    ld      hl, GFX_PATTERN
    ld      de, GFX_PATTERN + 256
    call    scroll_table
    ld      hl, GFX_COLOUR
    ld      de, GFX_COLOUR + 256
    call    scroll_table
    ld      a, PK8000_BANK_ROM
    out     ($80), a
    ; hl = start of the last row in the colour table
    ld      a, (__pk8000_colour)
    call    fill_row
    ld      h, (GFX_PATTERN + 23 * 256) / 256
    xor     a
    call    fill_row
    pop     bc
    pop     de
    ret

; Entry: hl = destination, de = source (both on a page boundary)
scroll_table:
    ld      b, 23
scroll_page:
    ld      a, (de)
    ld      (hl), a
    inc     e
    inc     l
    jp      nz, scroll_page
    inc     h
    inc     d
    dec     b
    jp      nz, scroll_page
    ret

; Fill the 256 bytes at hl with a
fill_row:
    ld      b, 0
fill_row_1:
    ld      (hl), a
    inc     l
    dec     b
    jp      nz, fill_row_1
    ret

    SECTION bss_clib

fill_sp:
    defw    0
