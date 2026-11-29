; Native backends, define slot: copy n tiles from the caller's source into the
; registered art, for ids first..first+n-1. The tiles are already in the
; backend's format, so this is a copy for the caller's convenience (the art
; may also be written into the table directly). A range outside the registered
; one, or no art, does nothing.
;
; enter: hl = source, de = first id, bc = n

    SECTION code_clib
    PUBLIC  __tile_nat_define

    EXTERN  __tile_nat_art
    EXTERN  __tile_nat_first
    EXTERN  __tile_nat_n
    EXTERN  __tile_nat_stride

__tile_nat_define:
    push    hl                  ; source
    ld      hl,(__tile_nat_n)
    ld      a,h
    or      l
    jr      z,leave             ; no art registered
    ld      a,b
    or      c
    jr      z,leave
    ld      hl,(__tile_nat_first)
    ex      de,hl               ; hl = first, de = the registered first
    or      a
    sbc     hl,de               ; hl = where the range starts in the art
    jr      c,leave
    push    hl
    add     hl,bc               ; where it ends
    jr      c,leave_pop
    ld      de,(__tile_nat_n)
    or      a
    sbc     hl,de               ; end - registered n
    jr      c,fits
    jr      nz,leave_pop        ; past the end
fits:
    pop     hl                  ; the offset in tiles
    ex      de,hl
    ld      a,(__tile_nat_stride)
    push    bc
    call    mul16x8             ; hl = offset * stride
    ld      de,(__tile_nat_art)
    add     hl,de
    ex      de,hl               ; de = the destination
    pop     bc
    push    de
    ld      a,(__tile_nat_stride)
    ld      d,b
    ld      e,c
    call    mul16x8             ; hl = n * stride
    ld      b,h
    ld      c,l
    pop     de
    pop     hl                  ; the source
    ldir
    ret
leave_pop:
    pop     hl
leave:
    pop     hl
    ret

; hl = de * a  (uses b, a)
mul16x8:
    ld      hl,0
    ld      b,8
mul:
    add     hl,hl
    rlca
    jr      nc,nobit
    add     hl,de
nobit:
    djnz    mul
    ret
