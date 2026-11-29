; Generic code to handle the pixel commands
; Define NEEDxxx before including
;
; Entry: hl = x
;        de = y
;
; The graphics mode is organised like the TMS9918 graphics II mode, the
; pattern byte for (x,y) is at:
;
;    ((y >> 3) << 8) | (x & $f8) | (y & 7)         bit $80 >> (x & 7)
;
; The VRAM is underneath the ROM: writes reach the RAM but a read returns the
; ROM, so we page the RAM in (interrupts off) for the read. __pk8000_bank is
; the bank value to put back, this may be RAM if we're inside swapgfxbk()

    EXTERN  __gfx_coords
    EXTERN  __pk8000_bank
    EXTERN  __pk8000_colour

    INCLUDE "classic/gfx/grafix.inc"

    ld      a, h
    and     a
    ret     nz                          ;x > 255
    ld      a, d
    and     a
    ret     nz                          ;y > 255
    ld      a, e
    cp      _GFX_MAXY
    ret     nc
    ld      (__gfx_coords), hl          ;x
    ex      de, hl
    ld      (__gfx_coords+2), hl        ;y
    ex      de, hl
    push    bc                          ;Save callers value
    ld      a, e                        ;a = y
    and     7
    ld      c, a
    ld      a, l                        ;a = x
    and     $f8
    or      c
    ld      c, a                        ;c = low byte of the address
    ld      a, e
    rrca
    rrca
    rrca
    and     $1f
    ld      b, a                        ;b = high byte of the address
    ld      a, l
    and     7
    ld      e, a
    ld      a, $80
    jp      z, have_mask                ;Pixel 0 is the leftmost
shift_mask:
    rrca
    dec     e
    jp      nz, shift_mask
have_mask:
    ld      d, a                        ;d = pixel mask
    ld      h, b
    ld      l, c                        ;hl = address
    di
    ld      a, $ff                      ;Page the RAM into slot 0
    out     ($80), a
    ld      e, (hl)
    ld      a, (__pk8000_bank)
    out     ($80), a
    ld      a, e
IF  NEEDplot
    or      d
    ld      (hl), a
    call    set_colour
ENDIF
IF  NEEDunplot
    ld      e, a
    ld      a, d
    cpl
    and     e
    ld      (hl), a
ENDIF
IF  NEEDxor
    xor     d
    ld      (hl), a
    call    set_colour
ENDIF
IF  NEEDpoint
    and     d
ENDIF
    pop     bc                          ;Restore callers
    ret

IF  NEEDplot | NEEDxor
; hl = pattern address, preserve it
set_colour:
    ld      a, h
    add     a, $20
    ld      h, a
    ld      a, (__pk8000_colour)
    ld      (hl), a
    ld      a, h
    sub     $20
    ld      h, a
    ret
ENDIF
