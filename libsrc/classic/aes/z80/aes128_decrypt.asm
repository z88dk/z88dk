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
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes128_decrypt

IF __CLASSIC
    PUBLIC  ___aes128_decrypt
    defc    ___aes128_decrypt = aes128_decrypt
ENDIF
