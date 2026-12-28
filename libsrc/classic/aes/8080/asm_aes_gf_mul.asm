; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; B * C -> A in GF(2^8), polynomial 0x11b. Eight trips.
; E is the product, D is the trip count. Preserves HL.
; Destroys BC and DE. The inverse holds a and a^14 in HL
; under its push, so this routine must not write HL.
;
; 8080. jr assembles as jp. There is no register rotate and
; no 8085 extended op, so the multiplier shift is rrca through
; A and the xtime is add a,a. l_mult is an integer product.

    SECTION code_clib

    PUBLIC  asm_aes_gf_mul

asm_aes_gf_mul:
    ld      de, 0x0800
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
