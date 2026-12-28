

    SECTION code_fp_dai32

    PUBLIC  l_f32_negate

l_f32_negate:
    ld      a, e                        ;top of the mantissa: 0 only for a zero
    or      a
    ret     z
    ld      a, d
    xor     $80
    ld      d, a
    ret
