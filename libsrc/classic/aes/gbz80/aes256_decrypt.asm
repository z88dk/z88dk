; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_aes256_decrypt_smallc
    PUBLIC  aes256_decrypt
    PUBLIC  _aes256_decrypt
    EXTERN  asm_aes256_decrypt

aes256_decrypt:
_aes256_decrypt:
asm_aes256_decrypt_smallc:
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes256_decrypt

IF __CLASSIC
    PUBLIC  ___aes256_decrypt
    defc    ___aes256_decrypt = aes256_decrypt
ENDIF
