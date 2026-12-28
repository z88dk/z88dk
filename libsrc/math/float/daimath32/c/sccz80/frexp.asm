
    SECTION code_fp

    PUBLIC  frexp


; float frexpf (float x, int8_t *pw2);
frexp:
IF  __CPU_INTEL__||__CPU_GBZ80__
    ld      hl, sp+2
    ld      c, (hl)                     ;pw2
    inc     hl
    ld      b, (hl)
    inc     hl
    ld      e, (hl)                     ;float
    inc     hl
    ld      d, (hl)
    inc     hl
    ld      a, (hl)
    inc     hl
    ld      h, (hl)
    ld      l, a
    ex      de, hl
ELSE
    pop     af                          ;Return
    pop     bc                          ;pw2
    pop     hl                          ;float
    pop     de
    push    de
    push    hl
    push    bc
    push    af
ENDIF

    ld      a, e                        ;top of the mantissa: 0 only for a zero
    or      a
    jr      z, store
    ld      a, d
    and     $7f                         ;7 bit signed exponent
    cp      $40
    jr      c, store
    or      $80
store:
    ld      (bc), a
    inc     bc
    rlca
    sbc     a
    ld      (bc), a
    ld      a, d
    and     $80                         ;exponent 0, keep the sign
    ld      d, a
    ret
