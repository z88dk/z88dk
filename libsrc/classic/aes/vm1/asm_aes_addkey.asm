; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; HL = block, DE = key. XOR 16 bytes. HL comes back. DE advances by 16.
;
; VM1. ld hl,sp+n is ld hl,nn / add hl,sp. djnz is
; dec b / jp nz. $18 is sub hl,de. DE walks the round keys.
; The core has no index register.

    SECTION code_clib

    PUBLIC  asm_aes_addkey

asm_aes_addkey:
    push    hl
    ld      b, 16
aes_add_b:
    ld      a, (de+)
    xor     (hl)
    ld      (hl+), a
    djnz    aes_add_b
    pop     hl
    ret
