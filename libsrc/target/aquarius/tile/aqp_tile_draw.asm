; Tile backend for the Aquarius+ hardware tilemap: draw.
;
; The tile map is the start of video RAM (page 20), 64 x 32 entries of a word:
; the tile number's low byte, then a byte with bit 0 = bit 8 of the tile number,
; bit 1 H-flip, bit 2 V-flip, bits 5-4 the palette, bit 6 priority over the
; sprites. The second byte is just bit 8 here: no flip, palette 0, no priority.
; A cell is at base + y * 128 + x * 2. The video RAM is paged into the bank at
; $C000 by the console's own routines, once for a run.
;
; An id outside the range given to tile_art_table is not drawn.
;
; run:  hl = n ids (words), a = n (1..255), c = x of the first, b = y
; draw: de = id, c = x, b = y

    MODULE  aqp_tile_draw

    SECTION code_clib
    PUBLIC  __aqp_tile_draw
    PUBLIC  __aqp_tile_run

    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __aquarius_video_base
    EXTERN  __aquarius_video_pagein
    EXTERN  __aquarius_video_pageout

__aqp_tile_draw:
    ld      (one_id),de
    ld      hl,one_id
    ld      a,1

__aqp_tile_run:
    ld      (r_ids),hl
    ld      (r_n),a
    ld      h,b
    ld      l,0
    srl     h
    rr      l                   ; y * 128
    ld      a,c
    add     a,a                 ; x * 2
    ld      e,a
    ld      d,0
    add     hl,de
    ld      de,(__aquarius_video_base)
    add     hl,de
    ld      (r_dest),hl
    call    __aquarius_video_pagein
cell:
    ld      hl,(r_ids)
    ld      e,(hl)
    inc     hl
    ld      d,(hl)
    inc     hl
    ld      (r_ids),hl
    ld      (r_id),de
    ld      hl,(__tile_nat_first)
    ex      de,hl               ; hl = the id, de = the first registered
    or      a
    sbc     hl,de               ; hl = the index
    jr      c,next              ; below the registered ids
    push    hl
    ld      de,(__tile_nat_n)
    sbc     hl,de               ; carry set when the index is below n
    pop     hl
    jr      nc,next             ; not defined: draw nothing
    ld      hl,(r_dest)
    ld      a,(r_id)
    ld      (hl),a
    inc     hl
    ld      a,(r_id+1)
    and     1                   ; bit 8 of the tile number
    ld      (hl),a
next:
    ld      hl,(r_dest)
    inc     hl
    inc     hl
    ld      (r_dest),hl
    ld      hl,r_n
    dec     (hl)
    jr      nz,cell
    call    __aquarius_video_pageout
    ret

    SECTION bss_clib

r_ids:      defw    0
r_dest:     defw    0
r_id:       defw    0
r_n:        defb    0
one_id:     defw    0
