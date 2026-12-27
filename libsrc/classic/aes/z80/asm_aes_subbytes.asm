; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; SubBytes. Sixteen bytes through the sbox. HL comes back.
;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. ld hl,sp+n is ld hl,nn / add hl,sp.
; djnz is native. DE walks the round keys. The core does
; not use IX.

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
