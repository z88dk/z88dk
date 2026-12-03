; Generic console backend, slot 9: tell the console about the art, if tile_define changed it (some targets,
; such as the X1, load hardware character RAM here). Only the blocks that
; hold an id of the registered range are sent: the font for ids below 128 and
; the UDGs for ids from 128, so art for ids 128 and up never touches the font.
; Returns 0, or -1 if the console cannot take it; the art then stays marked as
; changed.

    SECTION code_tile
    PUBLIC  __tile_gen_flush

    EXTERN  _console_ioctl
    EXTERN  __tile_art
    EXTERN  __tile_first
    EXTERN  __tile_end
    EXTERN  __tile_fontptr
    EXTERN  __tile_udgptr
    EXTERN  __tile_dirty

    defc    IOCTL_GENCON_SET_FONT32 = 3
    defc    IOCTL_GENCON_SET_UDGS = 5

__tile_gen_flush:
    ld      hl,0
    ld      a,(__tile_dirty)
    and     a
    ret     z
    ld      hl,(__tile_art)
    ld      a,h
    or      l
    ld      hl,0
    ret     z                   ; no art registered
    ld      a,(__tile_first)
    cp      128
    jr      nc,udgs             ; nothing below 128
    ld      hl,IOCTL_GENCON_SET_FONT32
    push    hl
    ld      hl,__tile_fontptr
    push    hl
    call    _console_ioctl
    pop     bc
    pop     bc
    ld      a,h
    or      l
    ret     nz
udgs:
    ld      a,(__tile_end)
    cp      129
    jr      c,done              ; nothing from 128
    ld      hl,IOCTL_GENCON_SET_UDGS
    push    hl
    ld      hl,__tile_udgptr
    push    hl
    call    _console_ioctl
    pop     bc
    pop     bc
    ld      a,h
    or      l
    ret     nz
done:
    xor     a
    ld      (__tile_dirty),a
    ld      h,a
    ld      l,a
    ret
