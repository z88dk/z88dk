; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_aes256_encrypt_callee
    PUBLIC  aes256_encrypt_callee
    PUBLIC  _aes256_encrypt_callee
    EXTERN  asm_aes256_encrypt

aes256_encrypt_callee:
_aes256_encrypt_callee:
asm_aes256_encrypt_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, de          ; gbz80 has no ex de,hl
    ld      de, bc
    jp      asm_aes256_encrypt

IF __CLASSIC
    PUBLIC  ___aes256_encrypt_callee
    defc    ___aes256_encrypt_callee = aes256_encrypt_callee
ENDIF
