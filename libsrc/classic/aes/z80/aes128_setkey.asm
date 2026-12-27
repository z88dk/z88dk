; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_aes128_setkey_smallc
    PUBLIC  aes128_setkey
    PUBLIC  _aes128_setkey
    EXTERN  asm_aes128_setkey

aes128_setkey:
_aes128_setkey:
asm_aes128_setkey_smallc:
    ld      hl, sp+4
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+2
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes128_setkey

IF __CLASSIC
    PUBLIC  ___aes128_setkey
    defc    ___aes128_setkey = aes128_setkey
ENDIF
