; Console for the tilemap: text goes through the name table, as in mode 1.
;
; With the tilemap backend the name table holds tile numbers, so the console
; cannot print by rewriting the pattern of each cell, as it does in graphics II.
; This gives it the mode 1 console instead (clear = fill the names with spaces,
; print = one name, scroll = copy names), which does not depend on the video mode,
; and puts the console font into the pattern generator as the tiles 32 to 127, in
; all three banks, with the console's current colours. The text colour is then
; whatever the font was given here, as it is in mode 1: a colour set afterwards
; does not change it.
;
; Tiles 32 to 127 are therefore the font: define tiles of your own from 128, or
; below 32. (The console's UDGs, 128 up, are tiles of your own: define them.)
;
; Setting the screen mode again gives the console back the functions of that mode.

    MODULE  tms_tile_map_console

    SECTION code_video_vdp
    PUBLIC  __tms9918_tile_map_console

    EXTERN  __vdp_mode1_term
    EXTERN  __tms9918_spec_funcs
    EXTERN  __tms9918_spec_funcs_end
    EXTERN  __tms9918_attribute
    EXTERN  __tms9918_pattern_generator
    EXTERN  __tms9918_colour_table
    EXTERN  generic_console_font32
    EXTERN  SETWRT
    EXTERN  __tms9918_tile_stream8

__tms9918_tile_map_console:
    ld      hl,__vdp_mode1_term
    ld      de,__tms9918_spec_funcs
    ld      bc,__tms9918_spec_funcs_end-__tms9918_spec_funcs
    ldir                        ; clear, print and scroll through the name table
    ld      a,(__tms9918_attribute)
    ld      hl,colours
    ld      b,8
fill:
    ld      (hl),a              ; the colour of every row of every character
    inc     hl
    djnz    fill
    ld      hl,(generic_console_font32)
    ld      (glyph),hl          ; the glyph of character 32
    ld      hl,32*8
    ld      (offset),hl         ; where character 32 is in a bank
    ld      a,96
    ld      (left),a
next_char:
    ld      hl,0
    ld      (bank),hl
    ld      a,3
    ld      (banks),a
next_bank:
    ld      hl,(offset)
    ld      de,(bank)
    add     hl,de
    push    hl                  ; where this character is in this bank
    ld      de,(__tms9918_pattern_generator)
    add     hl,de
    call    SETWRT
    ld      hl,(glyph)
    call    __tms9918_tile_stream8
    pop     hl
    ld      de,(__tms9918_colour_table)
    add     hl,de
    call    SETWRT
    ld      hl,colours
    call    __tms9918_tile_stream8
    ld      hl,(bank)
    ld      de,0x800            ; the next third's bank
    add     hl,de
    ld      (bank),hl
    ld      hl,banks
    dec     (hl)
    jr      nz,next_bank
    ld      hl,(glyph)
    ld      de,8
    add     hl,de
    ld      (glyph),hl
    ld      hl,(offset)
    add     hl,de
    ld      (offset),hl
    ld      hl,left
    dec     (hl)
    jr      nz,next_char
    ret

    SECTION bss_video_vdp

colours:    defs    8
glyph:      defw    0
offset:     defw    0
bank:       defw    0
left:       defb    0
banks:      defb    0
