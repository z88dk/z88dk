; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes128_decrypt_tab_callee
    PUBLIC  aes128_decrypt_tab_callee
    PUBLIC  _aes128_decrypt_tab_callee
    EXTERN  asm_aes128_decrypt_tab

aes128_decrypt_tab_callee:
_aes128_decrypt_tab_callee:
asm_aes128_decrypt_tab_callee:
ELSE
    PUBLIC  asm_aes128_decrypt_callee
    PUBLIC  aes128_decrypt_callee
    PUBLIC  _aes128_decrypt_callee
    EXTERN  asm_aes128_decrypt

aes128_decrypt_callee:
_aes128_decrypt_callee:
asm_aes128_decrypt_callee:
ENDIF
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, de          ; gbz80 has no ex de,hl
    ld      de, bc
IFDEF AES_TAB
    jp      asm_aes128_decrypt_tab
ELSE
    jp      asm_aes128_decrypt
ENDIF

IF __CLASSIC
IFDEF AES_TAB
    PUBLIC  ___aes128_decrypt_tab_callee
    defc    ___aes128_decrypt_tab_callee = aes128_decrypt_tab_callee
ELSE
    PUBLIC  ___aes128_decrypt_callee
    defc    ___aes128_decrypt_callee = aes128_decrypt_callee
ENDIF
ENDIF
