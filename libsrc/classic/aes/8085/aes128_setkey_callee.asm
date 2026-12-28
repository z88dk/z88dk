; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes128_setkey_tab_callee
    PUBLIC  aes128_setkey_tab_callee
    PUBLIC  _aes128_setkey_tab_callee
    EXTERN  asm_aes128_setkey_tab

aes128_setkey_tab_callee:
_aes128_setkey_tab_callee:
asm_aes128_setkey_tab_callee:
ELSE
    PUBLIC  asm_aes128_setkey_callee
    PUBLIC  aes128_setkey_callee
    PUBLIC  _aes128_setkey_callee
    EXTERN  asm_aes128_setkey

aes128_setkey_callee:
_aes128_setkey_callee:
asm_aes128_setkey_callee:
ENDIF
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, bc
IFDEF AES_TAB
    jp      asm_aes128_setkey_tab
ELSE
    jp      asm_aes128_setkey
ENDIF

IF __CLASSIC
IFDEF AES_TAB
    PUBLIC  ___aes128_setkey_tab_callee
    defc    ___aes128_setkey_tab_callee = aes128_setkey_tab_callee
ELSE
    PUBLIC  ___aes128_setkey_callee
    defc    ___aes128_setkey_callee = aes128_setkey_callee
ENDIF
ENDIF
