; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; AES-256 encrypt. Nr is 14. Entry: HL = block, DE = context. The block is
; updated in place. DE walks the round keys. HL is preserved by every
; step. The core does not use IX.
;
;
; FIPS-197 C.3: 0001..1f / 0011..ff -> 8ea2b7ca516745bfeafc49904b496089.

;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. ld hl,sp+n is ld hl,nn / add hl,sp.
; djnz is native. DE walks the round keys. The core does
; not use IX.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes256_encrypt_tab
    EXTERN  asm_aes_addkey
    EXTERN  asm_aes_subbytes_tab
    EXTERN  asm_aes_shiftrows
    EXTERN  asm_aes_mix
    MACRO AES_SUBBYTES
    call    asm_aes_subbytes_tab
    ENDM
asm_aes256_encrypt_tab:
ELSE
    PUBLIC  asm_aes256_encrypt
    EXTERN  asm_aes_addkey
    EXTERN  asm_aes_subbytes
    EXTERN  asm_aes_shiftrows
    EXTERN  asm_aes_mix
    MACRO AES_SUBBYTES
    call    asm_aes_subbytes
    ENDM
asm_aes256_encrypt:
ENDIF
    call    asm_aes_addkey
    ld      c, 13
aes256_enc_round:
    push    bc
    push    de
    AES_SUBBYTES
    call    asm_aes_shiftrows
    call    asm_aes_mix
    pop     de
    call    asm_aes_addkey
    pop     bc
    dec     c
    jp      nz, aes256_enc_round

    push    de
    AES_SUBBYTES
    call    asm_aes_shiftrows
    pop     de
    jp      asm_aes_addkey
