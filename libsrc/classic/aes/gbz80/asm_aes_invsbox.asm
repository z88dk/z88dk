; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; A -> A. Tails into the field inverse, which keeps HL.
;
; gbz80. ld hl,sp+n is native and forces Z to 0. (hl+) and
; (hl-) on A are native. djnz is dec b / jr nz. Pair copies
; are ld de,hl. DE walks the round keys. The core has no IX.

    SECTION code_clib

    PUBLIC  asm_aes_invsbox
    EXTERN  asm_aes_gf_inv

asm_aes_invsbox:
    ld      c, a
    rrca
    rrca
    ld      b, a
    ld      a, c
    rrca
    rrca
    rrca
    rrca
    rrca
    xor     b
    ld      b, a
    ld      a, c
    rlca
    xor     b
    xor     0x05
    jp      asm_aes_gf_inv
