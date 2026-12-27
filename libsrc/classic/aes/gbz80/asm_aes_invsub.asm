; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; InvSubBytes. Sixteen bytes through the inverse sbox. HL comes back.
;
; gbz80. ld hl,sp+n is native and forces Z to 0. (hl+) and
; (hl-) on A are native. djnz is dec b / jr nz. Pair copies
; are ld de,hl. DE walks the round keys. The core has no IX.

    SECTION code_clib

    PUBLIC  asm_aes_invsub
    EXTERN  asm_aes_invsbox

asm_aes_invsub:
    push    hl
    ld      b, 16
aes_is_b:
    push    bc
    ld      a, (hl)
    call    asm_aes_invsbox
    ld      (hl+), a
    pop     bc
    djnz    aes_is_b
    pop     hl
    ret
