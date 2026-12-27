; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; InvSubBytes. Sixteen bytes through the inverse sbox. HL comes back.
;
; 8080. ld hl,sp+n is ld hl,nn / add hl,sp and writes C.
; djnz is dec b / jp nz. (hl+) and (hl-) are the byte plus
; the increment. DE walks the round keys.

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
