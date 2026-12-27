; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; AES-128 encrypt. Entry: HL = block, DE = context. The block is
; updated in place. DE walks the round keys. HL is preserved by every
; step. The core does not use IX.
;
;
; FIPS-197 C.1: 00..0f / 0011..ff -> 69c4e0d86a7b0430d8cdb78070b4c55a.

;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. ld hl,sp+n is ld hl,nn / add hl,sp.
; djnz is native. DE walks the round keys. The core does
; not use IX.

    SECTION code_clib

    PUBLIC  asm_aes128_encrypt
    EXTERN  asm_aes_addkey
    EXTERN  asm_aes_subbytes
    EXTERN  asm_aes_shiftrows
    EXTERN  asm_aes_mix

asm_aes128_encrypt:
    call    asm_aes_addkey
    ld      c, 9
aes_enc_round:
    push    bc
    push    de
    call    asm_aes_subbytes
    call    asm_aes_shiftrows
    call    asm_aes_mix
    pop     de
    call    asm_aes_addkey
    pop     bc
    dec     c
    jp      nz, aes_enc_round

    push    de
    call    asm_aes_subbytes
    call    asm_aes_shiftrows
    pop     de
    jp      asm_aes_addkey
