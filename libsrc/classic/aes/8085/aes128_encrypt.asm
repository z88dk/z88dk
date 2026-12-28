; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes128_encrypt_tab_smallc
    PUBLIC  aes128_encrypt_tab
    PUBLIC  _aes128_encrypt_tab
    EXTERN  asm_aes128_encrypt_tab

aes128_encrypt_tab:
_aes128_encrypt_tab:
asm_aes128_encrypt_tab_smallc:
ELSE
    PUBLIC  asm_aes128_encrypt_smallc
    PUBLIC  aes128_encrypt
    PUBLIC  _aes128_encrypt
    EXTERN  asm_aes128_encrypt

aes128_encrypt:
_aes128_encrypt:
asm_aes128_encrypt_smallc:
ENDIF
    ld      de, sp+4
    ld      hl, (de)
    ld      bc, hl
    ld      de, sp+2
    ld      hl, (de)
    ld      de, bc
IFDEF AES_TAB
    jp      asm_aes128_encrypt_tab
ELSE
    jp      asm_aes128_encrypt
ENDIF

IF __CLASSIC
IFDEF AES_TAB
    PUBLIC  ___aes128_encrypt_tab
    defc    ___aes128_encrypt_tab = aes128_encrypt_tab
ELSE
    PUBLIC  ___aes128_encrypt
    defc    ___aes128_encrypt = aes128_encrypt
ENDIF
ENDIF
