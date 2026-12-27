; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_aes256_encrypt_smallc
    PUBLIC  aes256_encrypt
    PUBLIC  _aes256_encrypt
    EXTERN  asm_aes256_encrypt

aes256_encrypt:
_aes256_encrypt:
asm_aes256_encrypt_smallc:
    ld      de, sp+4
    ld      hl, (de)
    ld      bc, hl
    ld      de, sp+2
    ld      hl, (de)
    ld      de, bc
    jp      asm_aes256_encrypt

IF __CLASSIC
    PUBLIC  ___aes256_encrypt
    defc    ___aes256_encrypt = aes256_encrypt
ENDIF
