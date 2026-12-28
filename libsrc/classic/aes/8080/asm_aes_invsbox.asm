; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; A -> A. Tails into the field inverse, which keeps HL.
;
; 8080. ld hl,sp+n is ld hl,nn / add hl,sp and writes C.
; djnz is dec b / jp nz. (hl+) and (hl-) are the byte plus
; the increment. DE walks the round keys.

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
