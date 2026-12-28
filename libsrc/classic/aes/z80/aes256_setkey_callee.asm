; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes256_setkey_tab_callee
    PUBLIC  aes256_setkey_tab_callee
    PUBLIC  _aes256_setkey_tab_callee
    EXTERN  asm_aes256_setkey_tab

aes256_setkey_tab_callee:
_aes256_setkey_tab_callee:
asm_aes256_setkey_tab_callee:
ELSE
    PUBLIC  asm_aes256_setkey_callee
    PUBLIC  aes256_setkey_callee
    PUBLIC  _aes256_setkey_callee
    EXTERN  asm_aes256_setkey

aes256_setkey_callee:
_aes256_setkey_callee:
asm_aes256_setkey_callee:
ENDIF
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, bc
IFDEF AES_TAB
    jp      asm_aes256_setkey_tab
ELSE
    jp      asm_aes256_setkey
ENDIF

IF __CLASSIC
IFDEF AES_TAB
    PUBLIC  ___aes256_setkey_tab_callee
    defc    ___aes256_setkey_tab_callee = aes256_setkey_tab_callee
ELSE
    PUBLIC  ___aes256_setkey_callee
    defc    ___aes256_setkey_callee = aes256_setkey_callee
ENDIF
ENDIF
