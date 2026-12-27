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
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes128_encrypt

IF __CLASSIC
    PUBLIC  ___aes128_encrypt
    defc    ___aes128_encrypt = aes128_encrypt
ENDIF
