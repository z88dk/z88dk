; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_aes256_decrypt_callee
    PUBLIC  aes256_decrypt_callee
    PUBLIC  _aes256_decrypt_callee
    EXTERN  asm_aes256_decrypt

aes256_decrypt_callee:
_aes256_decrypt_callee:
asm_aes256_decrypt_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, de          ; gbz80 has no ex de,hl
    ld      de, bc
    jp      asm_aes256_decrypt

IF __CLASSIC
    PUBLIC  ___aes256_decrypt_callee
    defc    ___aes256_decrypt_callee = aes256_decrypt_callee
ENDIF
