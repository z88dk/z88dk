; Tile backend for TMS9918 graphics II used as a tilemap: define tiles by
; uploading them.
;
; A tile is 16 bytes: 8 pattern rows, then 8 colour bytes (ink in the high
; nibble, paper in the low), one for each row. Graphics II has a bank of 256
; patterns and colours for each third of the screen, so a tile is written into
; all three, and works in any row.
;
; Only ids in the range given to tile_art_table are taken; the art is not kept.
;
; enter: hl = source, de = first id, bc = n

    MODULE  tms_tile_map_define

    SECTION code_video_vdp
    PUBLIC  __tms9918_tile_map_define

    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __tms9918_pattern_generator
    EXTERN  __tms9918_colour_table
    EXTERN  SETWRT
    EXTERN  __tms9918_tile_stream8

__tms9918_tile_map_define:
    ld      (src),hl
    ld      (id),de
    ld      (left),bc
    ld      hl,(__tile_nat_n)
    ld      a,h
    or      l
    ret     z                   ; no range registered
    ld      a,b
    or      c
    ret     z
    ld      hl,(__tile_nat_first)
    ex      de,hl               ; hl = first, de = the registered first
    or      a
    sbc     hl,de
    ret     c                   ; below the registered range
    add     hl,bc
    ret     c
    ld      de,(__tile_nat_n)
    or      a
    sbc     hl,de               ; end - registered n
    jr      c,fits
    ret     nz                  ; past the registered range
fits:
next_tile:
    ld      hl,(id)
    add     hl,hl
    add     hl,hl
    add     hl,hl
    ld      (offset),hl         ; id * 8
    ld      hl,__tms9918_pattern_generator
    ld      de,(src)
    call    upload3             ; the 8 pattern bytes
    ld      hl,(src)
    ld      de,8
    add     hl,de
    ex      de,hl               ; de = source + 8
    ld      hl,__tms9918_colour_table
    call    upload3             ; the 8 colour bytes
    ld      hl,(src)
    ld      de,16
    add     hl,de
    ld      (src),hl
    ld      hl,(id)
    inc     hl
    ld      (id),hl
    ld      hl,(left)
    dec     hl
    ld      (left),hl
    ld      a,h
    or      l
    jr      nz,next_tile
    ret

; Write 8 bytes into each of the three banks.
; enter: hl = the address of the table's base (a word), de = the 8 bytes
upload3:
    ld      (bytes),de
    ld      e,(hl)
    inc     hl
    ld      d,(hl)
    ld      hl,(offset)
    add     hl,de               ; where the tile goes in the first bank
    ld      (vram),hl
    ld      a,3
    ld      (banks),a
bank:
    ld      hl,(vram)
    call    SETWRT
    ld      hl,(bytes)
    call    __tms9918_tile_stream8
    ld      hl,(vram)
    ld      de,0x800            ; the next third's bank
    add     hl,de
    ld      (vram),hl
    ld      hl,banks
    dec     (hl)
    jr      nz,bank
    ret

    SECTION bss_video_vdp

src:        defw    0
bytes:      defw    0
vram:       defw    0
offset:     defw    0
id:         defw    0
left:       defw    0
banks:      defb    0
