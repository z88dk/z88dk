; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; B * C -> A. Eight trips. E is the product, D is the trip count.
; Preserves HL. Destroys BC and DE.
;
; 8085. jr assembles as jp. add a,a is the xtime shift.
; rl de rotates DE left through carry. sra hl is an
; arithmetic shift of HL. The byte step uses neither.

    SECTION code_clib

    PUBLIC  asm_aes_gf_mul

asm_aes_gf_mul:
    ld      e, 0
    ld      d, 8
aes_mul_bit:
    ld      a, c
    rrca
    ld      c, a
    jr      nc, aes_mul_noxy

    ld      a, e
    xor     b
    ld      e, a
aes_mul_noxy:
    ld      a, b
    add     a, a
    jr      nc, aes_mul_nox

    xor     0x1b
aes_mul_nox:
    ld      b, a
    dec     d
    jr      nz, aes_mul_bit

    ld      a, e
    ret
