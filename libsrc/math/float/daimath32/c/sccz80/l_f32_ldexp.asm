;
; Intrinsic sccz80 routine to multiply by a power of 2
;
;
    SECTION code_fp_dai32

    PUBLIC  l_f32_ldexp

; Entry: a = adjustment for exponent
;       Stack: float, ret
; Exit: dehl = adjusted float

l_f32_ldexp:
    ld      c, a
    ld      a, e                        ;top of the mantissa: 0 only for a zero
    or      a
    ret     z
    ld      a, d
    add     c
    xor     d                           ;7 bit exponent, keep the sign
    and     127
    xor     d
    ld      d, a
    ret
