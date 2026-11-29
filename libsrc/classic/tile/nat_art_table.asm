; Helpers for a native backend whose art is n tiles of a fixed number of bytes
; in the caller's memory, in the format the backend asked for in its caps.
; The backend's art slot loads a with its stride and jumps here.
;
; enter: hl = table, c = first id, b = n, a = bytes per tile
;
; Ids first..first+n-1, with first+n <= 255 (255 is never drawn). Anything
; else, or n = 0, leaves no art registered, and nothing is drawn.

    SECTION code_clib
    PUBLIC  __tile_nat_art_table

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __tile_nat_stride

__tile_nat_art_table:
    ld      (__tile_nat_stride),a
    ld      (__tile_nat_art),hl
    ld      a,c
    add     a,b
    jr      c,none              ; past 255
    cp      255
    jr      z,ok
    jr      nc,none
ok:
    ld      a,c
    ld      (__tile_nat_first),a
    ld      a,b
    ld      (__tile_nat_n),a
    ret
none:
    xor     a
    ld      (__tile_nat_n),a
    ret
