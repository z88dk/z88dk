; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; B * C -> A in GF(2^8), polynomial 0x11b. Eight trips.
; E is the product, D is the trip count. Preserves HL.
; Destroys BC and DE. The inverse holds a and a^14 in HL
; under its push, so this routine must not write HL.
;
; gbz80. jr is native. rrc c is the multiplier shift, 36
; T-states a call under the through-A rotate and one byte
; shorter. add a,a writes Z and C; the branch tests C.
; l_mult is an integer product. The nibble construction and
; the unrolled trips are the larger forms rejected on z80.
; The core has no IX.

    SECTION code_clib

    PUBLIC  asm_aes_gf_mul

asm_aes_gf_mul:
    ld      de, 0x0800
aes_mul_bit:
    rrc     c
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
