

    SECTION code_fp_dai32
    PUBLIC  ldexp
    EXTERN  l_f32_ldexp

; float ldexpf (float x, int16_t pw2)
ldexp:
    ld      hl, 2
    add     hl, sp
    ld      a, (hl)                     ;pw2
    inc     hl
    inc     hl
    ld      c, (hl)                     ;float
    inc     hl
    ld      b, (hl)
    inc     hl
    ld      e, (hl)
    inc     hl
    ld      d, (hl)
    ld      l, c
    ld      h, b
    jp      l_f32_ldexp
