; Tile backend for TMS9918 graphics II: define tiles by uploading them.
;
; A tile is 16 bytes: 8 pattern rows, then 8 colour bytes (ink in the high
; nibble, paper in the low), one for each row. Graphics II has a bank of 256
; patterns and colours for each third of the screen, so a tile is written into
; all three, and works in any row.
;
; Only ids in the range given to tile_art_table are taken; the art is not kept.
;
; enter: c = first id, b = n, de = source

    MODULE  tms_tile_mode2_define

    SECTION code_video_vdp
    PUBLIC  __tms9918_tile_mode2_define

    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __tms9918_pattern_generator
    EXTERN  __tms9918_colour_table
    EXTERN  LDIRVM

__tms9918_tile_mode2_define:
    ld      a,(__tile_nat_n)
    and     a
    ret     z                   ; no range registered
    ld      a,b
    and     a
    ret     z
    ld      a,(__tile_nat_first)
    ld      h,a
    ld      a,c
    cp      h
    ret     c                   ; below the registered range
    sub     h
    add     a,b
    ret     c
    ld      h,a                 ; end of the range, relative to the registered first
    ld      a,(__tile_nat_n)
    cp      h
    ret     c                   ; past the registered range
    ld      (src),de
    ld      a,c
    ld      (id),a
    ld      a,b
    ld      (left),a
next_tile:
    ld      a,(id)
    ld      l,a
    ld      h,0
    add     hl,hl
    add     hl,hl
    add     hl,hl
    ld      (offset),hl         ; id * 8
    ld      hl,__tms9918_pattern_generator
    ld      de,(src)
    call    upload3             ; the 8 pattern bytes
    ld      hl,__tms9918_colour_table
    ld      de,(src)
    ld      bc,8
    ex      de,hl
    add     hl,bc
    ex      de,hl               ; de = source + 8
    call    upload3             ; the 8 colour bytes
    ld      hl,(src)
    ld      de,16
    add     hl,de
    ld      (src),hl
    ld      hl,id
    inc     (hl)
    ld      hl,left
    dec     (hl)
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
    ld      hl,(bytes)
    ld      de,(vram)
    ld      bc,8
    call    LDIRVM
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
id:         defb    0
left:       defb    0
banks:      defb    0
