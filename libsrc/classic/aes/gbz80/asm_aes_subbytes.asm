; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; SubBytes. Sixteen bytes through the sbox. HL comes back.
;
; gbz80. add sp,n opens and closes the mix frame.
; ld hl,sp+n is native. Both force Z to 0. (hl+) and (hl-)
; on A are native. djnz is dec b / jr nz. Pair copies are
; ld de,hl. DE walks the round keys.

    SECTION code_clib

    PUBLIC  asm_aes_subbytes
    EXTERN  asm_aes_sbox

asm_aes_subbytes:
    push    hl
    ld      b, 16
aes_sub_b:
    push    bc
    ld      a, (hl)
    call    asm_aes_sbox
    ld      (hl+), a
    pop     bc
    djnz    aes_sub_b
    pop     hl
    ret
