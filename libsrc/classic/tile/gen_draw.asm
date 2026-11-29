; Generic console backend, slot 0: draw one cell: set the ink and/or paper that differ from the last attribute
; given to the console, then call generic_console_printc.
;
; enter: de = id, c = x, b = y
; uses:  everything generic_console_printc and the console's set_ink and
;        set_paper use

    SECTION code_clib
    PUBLIC  __tile_gen_draw

    EXTERN  __tile_attrs
    EXTERN  __tile_attr_first
    EXTERN  __tile_attr_n
    EXTERN  __tile_curattr
    EXTERN  __tile_curvalid
    EXTERN  generic_console_set_ink
    EXTERN  generic_console_set_paper
    EXTERN  generic_console_printc

__tile_gen_draw:
    ld      a,d
    and     a
    ret     nz                  ; ids above 255 are not console characters
    ld      a,e
    ld      hl,(__tile_attrs)
    ld      d,a                 ; d = id
    ld      a,h
    or      l
    jr      z,draw              ; no attribute table
    ld      a,d
    ld      hl,__tile_attr_first
    sub     (hl)
    jr      c,draw              ; below the table
    inc     hl
    cp      (hl)
    jr      nc,draw             ; past the table
    ld      hl,(__tile_attrs)
    add     a,l
    ld      l,a
    jr      nc,lookup
    inc     h
lookup:
    ld      a,(hl)              ; a = attribute: ink | paper << 4
    ld      hl,__tile_curattr
    cp      (hl)
    jr      nz,change
    inc     hl
    bit     0,(hl)              ; is curattr known?
    jr      nz,draw
    dec     hl
change:
    ld      e,a                 ; e = new attribute
    xor     (hl)                ; a = bits that differ from the last one
    ld      (hl),e
    inc     hl
    bit     0,(hl)              ; was the last one known?
    ld      (hl),1
    jr      nz,known
    ld      a,255               ; no: set both
known:
    ld      l,a                 ; l = changed bits
    push    bc
    push    de
    push    hl
    ld      a,l
    and     15
    jr      z,paper             ; ink unchanged
    ld      a,e
    and     15
    call    generic_console_set_ink
    pop     hl
    pop     de
    push    de
    push    hl
paper:
    ld      a,l
    and     240
    jr      z,done              ; paper unchanged
    ld      a,e
    rrca
    rrca
    rrca
    rrca
    and     15
    call    generic_console_set_paper
done:
    pop     hl
    pop     de
    pop     bc
draw:
    ld      a,d
    ld      e,0                 ; not raw
    jp      generic_console_printc
