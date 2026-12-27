; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; HL = block, DE = key. XOR 16 bytes. HL comes back. DE advances by 16.
;
; gbz80. add sp,n opens and closes the mix frame.
; ld hl,sp+n is native. Both force Z to 0. (hl+) and (hl-)
; on A are native. djnz is dec b / jr nz. Pair copies are
; ld de,hl. DE walks the round keys.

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
