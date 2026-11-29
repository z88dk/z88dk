
; PK-8000 console driver
;
; Supports:
;   Mode 0: 40x24 text (6x8 characters), one global ink/paper pair (default)
;   Mode 1: 32x24 text (8x8 characters), ink/paper held per group of 8
;           character codes. We set all the groups to the same colour so it
;           behaves like the 40 column mode
;   Mode 2: 256x192 graphics with 32x24 text drawn into the bitmap, see
;           generic_console_gfx.asm. The graphics library (plot etc) works
;           in this mode
;
; The border is the same colour as the paper in 40 column mode, bordercolor()
; only has an effect in 32 column mode
;
; Select the mode with IOCTL_GENCON_SET_MODE, or from asm call
; __pk8000_set_mode with a = mode (nc = success)
;
; Memory layout (video registers are programmed in __pk8000_set_mode):
;   $0000  Text table (underneath the ROM: CPU writes go to the RAM, reads
;          return the ROM so when we need to read it we page the RAM in)
;   $3800  Font, 256 characters of 8 bytes. It is copied out of the ROM at
;          start up (same address as it's in the ROM), then CRT_FONT replaces
;          characters 32 to 127. All the modes use it, so a font or UDGs set
;          with the ioctls show in the text modes and in the graphics mode.
;          The graphics mode keeps its tables below this

    SECTION code_clib

    PUBLIC  generic_console_cls
    PUBLIC  generic_console_vpeek
    PUBLIC  generic_console_printc
    PUBLIC  generic_console_scrollup
    PUBLIC  generic_console_ioctl
    PUBLIC  generic_console_set_ink
    PUBLIC  generic_console_set_paper
    PUBLIC  generic_console_set_attribute
    PUBLIC  generic_console_plotc
    PUBLIC  generic_console_pointxy
    PUBLIC  __pk8000_set_mode
    PUBLIC  __pk8000_set_border
    PUBLIC  __pk8000_colour
    EXTERN  __pk8000_gfx_init
    EXTERN  __pk8000_gfx_cls
    EXTERN  __pk8000_gfx_printc
    EXTERN  __pk8000_gfx_vpeek
    EXTERN  __pk8000_gfx_scrollup
    EXTERN  generic_console_flags

    EXTERN  __console_w
    EXTERN  __console_h
    EXTERN  generic_console_font32
    EXTERN  generic_console_udg32


    INCLUDE "ioctl.def"
    PUBLIC  CLIB_GENCON_CAPS
    defc    CLIB_GENCON_CAPS=CAP_GENCON_UNDERLINE | CAP_GENCON_FG_COLOUR | CAP_GENCON_BG_COLOUR | CAP_GENCON_CUSTOM_FONT | CAP_GENCON_UDGS

; Paging the RAM into slot 0 is done through port $80 (2 bits per 16k slot,
; 0 = ROM, 3 = RAM). Interrupts are disabled around that: the IRQ vector is in
; the ROM, and C programs on this target run with interrupts off
    defc    PK8000_BANK_ROM = $fc
    defc    PK8000_BANK_RAM = $ff

    defc    PK8000_FONT = $3800

; Entry: a = ioctl, de = arg
; The mode is held in a byte, 0 = 40 column, 1 = 32 column, 2 = 256x192 graphics
; The font is the 96 characters from 32 up, the UDGs are the 128 characters
; from 128 up, both with 8 bytes for each character
generic_console_ioctl:
    ex      de, hl
    ld      e, (hl)                 ; de = what the argument points to
    inc     hl
    ld      d, (hl)
    cp      IOCTL_GENCON_SET_UDGS
    jp      z, ioctl_udgs
    cp      IOCTL_GENCON_SET_FONT32
    jp      z, ioctl_font
    cp      IOCTL_GENCON_SET_MODE
    jp      nz, ioctl_failure
    ld      a, e
    call    __pk8000_set_mode
    ret     c
    call    generic_console_cls
    and     a
    ret

ioctl_udgs:
    ld      (generic_console_udg32), de
    ld      hl, PK8000_FONT + 128 * 8
    ld      bc, 128 * 8
    jp      copy_font

ioctl_font:
    ld      (generic_console_font32), de
    ld      hl, PK8000_FONT + 32 * 8
    ld      bc, 96 * 8
    call    copy_font
    and     a
    ret

; Entry: hl = destination, de = source, bc = number of bytes
; Exit:  nc
copy_font:
    ld      a, (de)
    ld      (hl), a
    inc     de
    inc     hl
    dec     bc
    ld      a, b
    or      c
    jp      nz, copy_font
    ret

ioctl_failure:
    scf
    ret

; Set the video mode
; Entry: a = mode (0 = 40 column, 1 = 32 column, 2 = graphics)
; Exit:  nc = success, c = unknown mode
__pk8000_set_mode:
    and     a
    jp      z, set_mode_40
    cp      1
    jp      z, set_mode_32
    cp      2
    jp      z, set_mode_gfx
    scf
    ret

set_mode_40:
    ld      (__pk8000_mode), a
    ld      a, 40
    ld      (__console_w), a
    ld      a, $20                  ; 40 column text, VRAM page 0
    jp      set_mode_regs

set_mode_32:
    ld      (__pk8000_mode), a
    ld      a, 32
    ld      (__console_w), a
    xor     a                       ; 32 column text, VRAM page 0
set_mode_regs:
    out     ($84), a
    xor     a
    out     ($90), a                ; Text table at $0000
    ld      a, PK8000_FONT / 1024
    out     ($91), a                ; Font table
    ld      a, (__pk8000_colour)
    jp      apply_colour

set_mode_gfx:
    ld      (__pk8000_mode), a
    ld      a, 32
    ld      (__console_w), a
    call    __pk8000_gfx_init
    xor     a
    out     ($90), a                ; Not used
    ld      a, $1800 / 1024
    out     ($91), a                ; Name table at $1800
    ld      a, $ff
    out     ($92), a                ; Pattern table at $0000 (inverted bit 3)
    ld      a, $f7
    out     ($93), a                ; Colour table at $2000 (inverted bit 3)
    ld      a, $10                  ; Graphics, VRAM page 0
    out     ($84), a
    ld      a, (__pk8000_colour)
    jp      apply_colour

; a = colour (conio 0..15)
generic_console_set_ink:
    call    map_colour
    ld      b, a
    ld      a, (__pk8000_colour)
    and     $f0
    or      b
    jp      set_colour

generic_console_set_paper:
    call    map_colour
    rlca
    rlca
    rlca
    rlca
    ld      b, a
    ld      a, (__pk8000_colour)
    and     $0f
    or      b
set_colour:
    ld      (__pk8000_colour), a
; a = colour byte: paper in the top nibble, ink in the bottom
; Port $88 is the text colour in 40 column mode, where the paper nibble is
; also the border so the border colour cannot be set separately. In 32 column
; mode the text colours are in a table at ports $a0 - $bf, one per group of 8
; character codes, and port $88 holds the border colour in the top nibble
apply_colour:
    ld      b, a
    ld      a, (__pk8000_mode)
    and     a
    jp      nz, apply_colour_border
    ld      a, b
    out     ($88), a
    ret

apply_colour_border:
    ld      a, (__pk8000_border)
    rlca
    rlca
    rlca
    rlca
    ld      c, a
    ld      a, b
    and     $0f
    or      c
    out     ($88), a
    ld      a, (__pk8000_mode)
    cp      1
    ret     nz                      ; Graphics mode has colours in the VRAM
    ld      a, b
cnt     defl    0
    rept    32
    out     ($a0+cnt), a
cnt     defl    cnt+1
    endr
    ret

; Set the border colour, used in 32 column mode only
; Entry: a = colour (conio 0..15)
__pk8000_set_border:
    call    map_colour
    ld      (__pk8000_border), a
    ld      a, (__pk8000_colour)
    jp      apply_colour

generic_console_set_attribute:
    ret

; Map the conio colour in a (0-15) to the pk8000 palette
map_colour:
    and     $0f
    ld      e, a
    ld      d, 0
    ld      hl, colour_map
    add     hl, de
    ld      a, (hl)
    ret

generic_console_cls:
    ld      a, (__pk8000_mode)
    cp      2
    jp      z, __pk8000_gfx_cls
    ld      a, (__console_h)
    ld      b, a
    ld      c, 0
    call    xypos                   ; hl = size of the text table
    ld      b, h
    ld      c, l
    dec     bc
    ld      hl, 0
cls_1:
    ld      (hl), 32
    inc     hl
    dec     bc
    ld      a, b
    or      c
    jp      nz, cls_1
    ret


; c = x
; b = y
; a = d = character to print
; e = raw
generic_console_plotc:
generic_console_printc:
    ld      a, (__pk8000_mode)
    cp      2
    jp      z, __pk8000_gfx_printc
    call    xypos
    ld      (hl), d
    ret

;Entry: c = x,
;       b = y
;       e = rawmode
;Exit:  nc = success
;        a = character,
;        c = failure
generic_console_pointxy:
generic_console_vpeek:
    ld      a, (__pk8000_mode)
    cp      2
    jp      z, __pk8000_gfx_vpeek
    call    xypos
    di
    ld      a, PK8000_BANK_RAM
    out     ($80), a
    ld      e, (hl)
    ld      a, PK8000_BANK_ROM
    out     ($80), a
    ld      a, e                    ; All 8 bits, there are UDGs from 128
    and     a                       ; nc
    ret


; b = row
; c = column
; Exit: hl = address in the text table
xypos:
    ld      l, b
    ld      h, 0
    add     hl, hl
    add     hl, hl
    add     hl, hl
    add     hl, hl
    add     hl, hl                  ; row * 32
    ld      a, (__pk8000_mode)
    and     a
    jp      nz, xypos_1
    add     hl, hl                  ; 40 column text has a stride of 64
xypos_1:
    ld      b, 0
    add     hl, bc
    ret

; Exit: bc = bytes per row in the text table
get_stride:
    ld      bc, 64
    ld      a, (__pk8000_mode)
    and     a
    ret     z
    ld      bc, 32
    ret


generic_console_scrollup:
    ld      a, (__pk8000_mode)
    cp      2
    jp      z, __pk8000_gfx_scrollup
    push    de
    push    bc
    di
    ld      a, PK8000_BANK_RAM
    out     ($80), a
    ld      hl, 0                   ; Destination: row 0
    call    get_stride
    ld      d, b
    ld      e, c                    ; Source: row 1
    ld      a, (__console_h)
    dec     a
    ld      b, a
scroll_row:
    push    bc
    push    hl
    push    de
    ld      a, (__console_w)
    ld      c, a
scroll_col:
    ld      a, (de)
    ld      (hl), a
    inc     hl
    inc     de
    dec     c
    jp      nz, scroll_col
    pop     de
    pop     hl
    call    get_stride
    add     hl, bc
    ex      de, hl
    add     hl, bc
    ex      de, hl
    pop     bc
    dec     b
    jp      nz, scroll_row
    ; hl = start of the last row, blank it
    ld      a, (__console_w)
    ld      b, a
    ld      a, 32
scroll_clr:
    ld      (hl), a
    inc     hl
    dec     b
    jp      nz, scroll_clr
    ld      a, PK8000_BANK_ROM
    out     ($80), a
    pop     bc
    pop     de
    ret

    SECTION rodata_clib

; conio colour -> pk8000 palette. The pk8000 has no dark grey, entries 0 and 1
; are both black
colour_map:
    defb    $00, $04, $02, $06, $08, $0c, $0a, $0e      ; black blue green cyan red magenta brown lightgrey
    defb    $0e, $05, $03, $07, $09, $0d, $0b, $0f      ; darkgrey lightblue lightgreen lightcyan lightred lightmagenta yellow white

    SECTION data_clib

; Paper in the top nibble, ink in the bottom
__pk8000_colour:
    defb    $0f

; Border colour (32 column mode only), a pk8000 palette index
__pk8000_border:
    defb    0

    SECTION bss_clib

__pk8000_mode:
    defb    0


    SECTION code_crt_init

    EXTERN  CRT_FONT

    ; The video chip only reads RAM, so copy the 8x8 font out of the ROM
    ; into RAM. This gives us the characters outside 32 to 127 too
    ld      hl, PK8000_FONT
    ld      de, PK8000_FONT
    ld      bc, $0800
    call    copy_font
    ; CRT_FONT replaces characters 32 to 127, 0 keeps the ROM font
    ld      de, CRT_FONT
    ld      a, d
    or      e
    ld      hl, PK8000_FONT + 32 * 8
    ld      bc, 96 * 8
    call    nz, copy_font
    xor     a
    call    __pk8000_set_mode


    SECTION code_crt_exit

    ; Put the screen back as BASIC has it: 40 column text at $0000 with its
    ; own copy of the font at $0800, white on black. Make sure the ROM is
    ; paged in
    ld      a, PK8000_BANK_ROM
    out     ($80), a
    ld      a, $20
    out     ($84), a
    xor     a
    out     ($90), a
    ld      a, $0800 / 1024
    out     ($91), a
    ld      a, $0f
    out     ($88), a
