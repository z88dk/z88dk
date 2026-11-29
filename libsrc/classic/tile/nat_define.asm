; Native backends, define slot: copy n tiles from the caller's source into the
; registered art, for ids first..first+n-1. The tiles are already in the
; backend's format, so this is a copy for the caller's convenience (the art
; may also be written into the table directly). A range outside the registered
; one, or no art, does nothing.
;
; enter: c = first id, b = n, de = source

    SECTION code_clib
    PUBLIC  __tile_nat_define

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __tile_nat_stride

__tile_nat_define:
    ld      a,(__tile_nat_n)
    and     a
    ret     z                   ; no art registered
    ld      a,b
    and     a
    ret     z
    ld      a,(__tile_nat_first)
    ld      h,a
    ld      a,c
    cp      h
    ret     c                   ; below the registered range
    sub     h
    ld      l,a                 ; l = first - registered first
    add     a,b
    ret     c
    ld      h,a                 ; h = end of the range, relative to the registered first
    ld      a,(__tile_nat_n)
    cp      h
    ret     c                   ; past the registered range
    ld      a,(__tile_nat_stride)
    ld      c,a                 ; c = stride
    push    de                  ; source
    ld      a,l
    ld      hl,0                ; offset = (first - registered first) * stride
    and     a
    jr      z,offset_done
    ld      e,c
    ld      d,0
offset:
    add     hl,de
    dec     a
    jr      nz,offset
offset_done:
    ld      de,(__tile_nat_art)
    add     hl,de
    ex      de,hl               ; de = destination
    ld      hl,0                ; length = n * stride
    ld      a,b
    ld      b,0
count:
    add     hl,bc
    dec     a
    jr      nz,count
    ld      b,h
    ld      c,l
    pop     hl                  ; source
    ldir
    ret
