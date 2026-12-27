; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_aes128_encrypt_smallc
    PUBLIC  aes128_encrypt
    PUBLIC  _aes128_encrypt
    EXTERN  asm_aes128_encrypt

aes128_encrypt:
_aes128_encrypt:
asm_aes128_encrypt_smallc:
    ld      de, sp+4
    ld      hl, (de)
    ld      bc, hl
    ld      de, sp+2
    ld      hl, (de)
    ld      de, bc
    jp      asm_aes128_encrypt

IF __CLASSIC
    PUBLIC  ___aes128_encrypt
    defc    ___aes128_encrypt = aes128_encrypt
ENDIF
