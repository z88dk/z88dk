; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; HL = block, DE = key. XOR 16 bytes. HL comes back. DE advances by 16.
;
; 8080. ld hl,sp+n is ld hl,nn / add hl,sp and writes C.
; djnz is dec b / jp nz. (hl+) and (de+) are the byte plus
; the increment. DE walks the round keys.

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
