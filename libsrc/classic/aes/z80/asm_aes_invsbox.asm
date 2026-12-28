; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; A -> A. Tails into the field inverse, which keeps HL.
;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. ld hl,sp+n is ld hl,nn / add hl,sp.
; djnz is native. DE walks the round keys. The core does
; not use IX.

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
