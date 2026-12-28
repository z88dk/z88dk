; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; Affine over the inverse: y ^= rotl(y, 1..4) ^ 0x63. sbox(0) = 0x63.
; Preserves HL. Destroys BC and DE.
;
; VM1. jr assembles as jp. $18 is sub hl,de. add a,a is
; the xtime shift. The core has no index register.

    SECTION code_clib

    PUBLIC  asm_aes_sbox
    EXTERN  asm_aes_gf_inv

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
