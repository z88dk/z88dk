; Generic console backend, slot 3: register the art.
;
; enter: hl = table, de = first id, bc = n (both must fit in a byte)
;
; Register the caller's art: n tiles of 8 bytes for ids first..first+n-1,
; with first >= 32 and first+n <= 255. Anything else disables art.
;
; The console wants its font (ids 32..127) and UDGs (128..255) as blocks, so
; the pointers it is given are those of a table that held all of ids 32..255,
; with the caller's bytes where they belong. Only the blocks that hold an id
; of the range are handed over, so a table of ids 128 and up never touches
; the console font. If the range reaches into 32..127 the caller must define
; the whole of 32..127, since the console takes it all.
; The console is told by tile_flush().

    SECTION code_tile
    PUBLIC  __tile_gen_art_table

    EXTERN  __tile_art
    EXTERN  __tile_first
    EXTERN  __tile_end
    EXTERN  __tile_fontptr
    EXTERN  __tile_udgptr
    EXTERN  __tile_dirty

__tile_gen_art_table:
    ld      a,d
    or      b
    jr      nz,disable          ; ids above 255 are not console characters
    ld      b,c                 ; b = n
    ld      c,e                 ; c = first
    ld      a,c
    cp      32
    jr      c,disable
    add     a,b
    jr      c,disable           ; past 255
    cp      255
    jr      z,ok
    jr      nc,disable
ok:
    ld      (__tile_end),a
    ld      a,b
    and     a
    jr      z,disable
    ld      a,c
    ld      (__tile_first),a
    sub     32
    ld      e,a
    ld      d,0
    ex      de,hl               ; de = table, hl = first - 32
    add     hl,hl
    add     hl,hl
    add     hl,hl               ; (first - 32) * 8
    ex      de,hl               ; hl = table, de = offset
    or      a
    sbc     hl,de               ; hl = table - offset: where id 32 would be
    ld      (__tile_art),hl
    ld      (__tile_fontptr),hl
    ld      de,96*8
    add     hl,de
    ld      (__tile_udgptr),hl
    ld      a,1
    ld      (__tile_dirty),a
    ret
disable:
    ld      hl,0
    ld      (__tile_art),hl
    xor     a
    ld      (__tile_dirty),a
    ret
