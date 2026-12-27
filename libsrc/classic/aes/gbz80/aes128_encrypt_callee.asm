; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_aes128_encrypt_callee
    PUBLIC  aes128_encrypt_callee
    PUBLIC  _aes128_encrypt_callee
    EXTERN  asm_aes128_encrypt

aes128_encrypt_callee:
_aes128_encrypt_callee:
asm_aes128_encrypt_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, de          ; gbz80 has no ex de,hl
    ld      de, bc
    jp      asm_aes128_encrypt

IF __CLASSIC
    PUBLIC  ___aes128_encrypt_callee
    defc    ___aes128_encrypt_callee = aes128_encrypt_callee
ENDIF
