; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; GF(2^8) for AES. Polynomial 0x11b, reduced as xtime: shift, and
; xor 0x1b when the high bit was set. No table.
;
; asm_aes_xtime preserves BC, DE, and HL. The others preserve HL and
; destroy BC and DE. The core does not use IX.

;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. jr is native. The trip count sits in D.
; add a,a is the xtime shift. The core does not use IX.
; asm_aes_xtime keeps BC, DE, and HL.

    SECTION code_clib

    PUBLIC  asm_aes_xtime
    PUBLIC  asm_aes_gf_mul
    PUBLIC  asm_aes_gf_inv
    PUBLIC  asm_aes_sbox

asm_aes_xtime:
    add     a, a
    ret     nc

    xor     0x1b
    ret

; B * C -> A. Eight trips. E is the product, D is the trip count.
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

; A -> A. a^254 by six squarings. Zero returns zero without a push.
asm_aes_gf_inv:
    or      a
    ret     z

    push    hl
    ld      b, a
    ld      c, a
    call    asm_aes_gf_mul
    ld      e, a
    ld      d, a
    ld      c, 6
aes_inv_loop:
    push    bc
    push    de
    ld      b, e
    ld      c, e
    call    asm_aes_gf_mul
    pop     de
    ld      e, a
    push    de
    ld      b, d
    ld      c, e
    call    asm_aes_gf_mul
    pop     de
    ld      d, a
    pop     bc
    dec     c
    jr      nz, aes_inv_loop

    ld      a, d
    pop     hl
    ret

; Affine over the inverse: y ^= rotl(y, 1..4) ^ 0x63. sbox(0) = 0x63.
asm_aes_sbox:
    call    asm_aes_gf_inv
    ld      b, a
    ld      c, a
    ld      d, 4
aes_sbox_rot:
    ld      a, c
    rlca
    ld      c, a
    xor     b
    ld      b, a
    dec     d
    jr      nz, aes_sbox_rot

    ld      a, b
    xor     0x63
    ret
