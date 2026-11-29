
    SECTION code_clib

    PUBLIC  w_pixeladdress

; Entry  hl = x
;        de = y
; Exit: hl = de = address of the pattern byte
;        a = pixel number (0 = leftmost), Fz = pixel 0
; Uses: a, bc, de, hl
w_pixeladdress:
    ld      a, e
    and     7
    ld      c, a
    ld      a, l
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
    ld      h, b
    ld      l, c
    ld      d, b
    ld      e, c
    ret
