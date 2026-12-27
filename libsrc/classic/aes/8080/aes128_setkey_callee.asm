; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_aes128_setkey_callee
    PUBLIC  aes128_setkey_callee
    PUBLIC  _aes128_setkey_callee
    EXTERN  asm_aes128_setkey

aes128_setkey_callee:
_aes128_setkey_callee:
asm_aes128_setkey_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, bc
    jp      asm_aes128_setkey

IF __CLASSIC
    PUBLIC  ___aes128_setkey_callee
    defc    ___aes128_setkey_callee = aes128_setkey_callee
ENDIF
