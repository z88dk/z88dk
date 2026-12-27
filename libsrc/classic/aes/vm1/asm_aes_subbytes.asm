; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; SubBytes. Sixteen bytes through the sbox. HL comes back.
;
; VM1. ld hl,sp+n is ld hl,nn / add hl,sp. djnz is
; dec b / jp nz. $18 is sub hl,de. DE walks the round keys.
; The core has no index register.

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
