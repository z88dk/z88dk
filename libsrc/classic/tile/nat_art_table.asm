; Helpers for a native backend whose art is n tiles of a fixed number of bytes
; in the caller's memory, in the format the backend asked for in its caps.
; The backend's art slot loads a with its stride and jumps here.
;
; enter: hl = table, de = first id, bc = n, a = bytes per tile
;
; Ids first..first+n-1; the top id is 0xFFFE, as 0xFFFF is never drawn. Anything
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
    ld      a,b
    or      c
    jr      z,none
    ld      h,d
    ld      l,e
    add     hl,bc               ; first + n
    jr      c,none              ; past 0xFFFF
    ld      (__tile_nat_first),de
    ld      (__tile_nat_n),bc
    ret
none:
    ld      hl,0
    ld      (__tile_nat_n),hl
    ret
