; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; InvSubBytes. Sixteen bytes through the inverse sbox. HL comes back.
;
; VM1. ld hl,sp+n is ld hl,nn / add hl,sp. djnz is
; dec b / jp nz. $18 is sub hl,de. DE walks the round keys.
; The core has no index register.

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
