; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; B * C -> A in GF(2^8), polynomial 0x11b. Eight trips.
; E is the product, D is the trip count. Preserves HL.
; Destroys BC and DE. The inverse holds a and a^14 in HL
; under its push, so this routine must not write HL.
;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. rrc c is the multiplier shift. It is one
; byte under ld a,c / rrca / ld c,a, and three bytes under
; that sequence on the Rabbit 4000, which prefixes the loads
; (29 bytes here, 33 for the through-A loop). It is faster
; on each of those CPUs. add a,a is the xtime: sla b ties a
; uniform byte and costs a byte. l_mult is an integer product.
; A 2-bit carryless nibble product was 252 bytes and about
; 17180 T-states a call. Eight open trips were 124 bytes.
; The 256-byte S-box table is the speed path.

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
