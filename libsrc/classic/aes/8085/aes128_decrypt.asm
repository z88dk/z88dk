; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_aes128_decrypt_smallc
    PUBLIC  aes128_decrypt
    PUBLIC  _aes128_decrypt
    EXTERN  asm_aes128_decrypt

aes128_decrypt:
_aes128_decrypt:
asm_aes128_decrypt_smallc:
    ld      de, sp+4
    ld      hl, (de)
    ld      bc, hl
    ld      de, sp+2
    ld      hl, (de)
    ld      de, bc
    jp      asm_aes128_decrypt

IF __CLASSIC
    PUBLIC  ___aes128_decrypt
    defc    ___aes128_decrypt = aes128_decrypt
ENDIF
