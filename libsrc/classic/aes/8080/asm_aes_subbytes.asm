; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; SubBytes. Sixteen bytes through the sbox. HL comes back.
;
; 8080. ld hl,sp+n is ld hl,nn / add hl,sp and writes C.
; djnz is dec b / jp nz. (hl+) and (de+) are the byte plus
; the increment. DE walks the round keys.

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
