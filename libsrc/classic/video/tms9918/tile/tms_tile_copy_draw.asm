; Tile backend for TMS9918 graphics II (mode 2): draw a tile by copying its
; pattern and its colours into the pattern slot of the cell.
;
; The console works the same way: the name table is one to one (a cell's name
; is its number), so the cell's pattern is at 8 * (y * 32 + x) in the pattern
; generator and in the colour table, whichever third of the screen it is in. The
; name table is left alone, so there is no limit on the number of tiles (a tile
; is a 16 bit id into the art table) and the console can still print text.
;
; A tile is 16 bytes: 8 pattern rows, then a colour byte for each (ink in the
; high nibble, paper in the low). The art table is the caller's, and can be in
; ROM. A changed cell is two SETWRTs and 16 unrolled writes to the VDP.
;
; enter: de = id, c = x, b = y

    MODULE  tms_tile_copy_draw

    SECTION code_video_vdp
    PUBLIC  __tms9918_tile_copy_draw

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __tms9918_pattern_generator
    EXTERN  __tms9918_colour_table
    EXTERN  SETWRT
    EXTERN  __tms9918_tile_stream8

__tms9918_tile_copy_draw:
    ld      hl,(__tile_nat_first)
    ex      de,hl               ; hl = the id, de = the first registered
    or      a
    sbc     hl,de               ; hl = the index
    ret     c                   ; below the registered ids
    push    hl
    ld      de,(__tile_nat_n)
    sbc     hl,de               ; carry set when the index is below n
    pop     hl
    ret     nc                  ; not defined: draw nothing
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 16
    ld      de,(__tile_nat_art)
    add     hl,de
    ld      (src),hl            ; the tile
    ld      l,b
    ld      h,0
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; y * 32
    ld      a,l
    or      c
    ld      l,a                 ; + x: the cell's number, 0 to 767
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; * 8: where its pattern and colours are
    ld      (offset),hl
    ld      de,(__tms9918_pattern_generator)
    add     hl,de
    call    SETWRT              ; the pattern's address in VRAM
    ld      hl,(src)
    call    __tms9918_tile_stream8      ; the 8 pattern rows
    ld      (src),hl            ; and hl is the 8 colour bytes
    ld      hl,(offset)
    ld      de,(__tms9918_colour_table)
    add     hl,de
    call    SETWRT              ; their address in VRAM
    ld      hl,(src)
    jp      __tms9918_tile_stream8

    SECTION bss_video_vdp

src:        defw    0
offset:     defw    0
