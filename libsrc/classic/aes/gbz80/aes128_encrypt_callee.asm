; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes128_encrypt_tab_callee
    PUBLIC  aes128_encrypt_tab_callee
    PUBLIC  _aes128_encrypt_tab_callee
    EXTERN  asm_aes128_encrypt_tab

aes128_encrypt_tab_callee:
_aes128_encrypt_tab_callee:
asm_aes128_encrypt_tab_callee:
ELSE
    PUBLIC  asm_aes128_encrypt_callee
    PUBLIC  aes128_encrypt_callee
    PUBLIC  _aes128_encrypt_callee
    EXTERN  asm_aes128_encrypt

aes128_encrypt_callee:
_aes128_encrypt_callee:
asm_aes128_encrypt_callee:
ENDIF
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, de          ; gbz80 has no ex de,hl
    ld      de, bc
IFDEF AES_TAB
    jp      asm_aes128_encrypt_tab
ELSE
    jp      asm_aes128_encrypt
ENDIF

IF __CLASSIC
IFDEF AES_TAB
    PUBLIC  ___aes128_encrypt_tab_callee
    defc    ___aes128_encrypt_tab_callee = aes128_encrypt_tab_callee
ELSE
    PUBLIC  ___aes128_encrypt_callee
    defc    ___aes128_encrypt_callee = aes128_encrypt_callee
ENDIF
ENDIF
