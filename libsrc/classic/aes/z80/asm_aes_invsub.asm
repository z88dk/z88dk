; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; InvSubBytes. Sixteen bytes through the inverse sbox. HL comes back.
;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. ld hl,sp+n is ld hl,nn / add hl,sp.
; djnz is native. DE walks the round keys. The core does
; not use IX.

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
