; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_aes256_setkey_smallc
    PUBLIC  aes256_setkey
    PUBLIC  _aes256_setkey
    EXTERN  asm_aes256_setkey

aes256_setkey:
_aes256_setkey:
asm_aes256_setkey_smallc:
    ld      hl, sp+4
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+2
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes256_setkey

IF __CLASSIC
    PUBLIC  ___aes256_setkey
    defc    ___aes256_setkey = aes256_setkey
ENDIF
