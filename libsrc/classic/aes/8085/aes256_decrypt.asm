; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes256_decrypt_tab_smallc
    PUBLIC  aes256_decrypt_tab
    PUBLIC  _aes256_decrypt_tab
    EXTERN  asm_aes256_decrypt_tab

aes256_decrypt_tab:
_aes256_decrypt_tab:
asm_aes256_decrypt_tab_smallc:
ELSE
    PUBLIC  asm_aes256_decrypt_smallc
    PUBLIC  aes256_decrypt
    PUBLIC  _aes256_decrypt
    EXTERN  asm_aes256_decrypt

aes256_decrypt:
_aes256_decrypt:
asm_aes256_decrypt_smallc:
ENDIF
    ld      de, sp+4
    ld      hl, (de)
    ld      bc, hl
    ld      de, sp+2
    ld      hl, (de)
    ld      de, bc
IFDEF AES_TAB
    jp      asm_aes256_decrypt_tab
ELSE
    jp      asm_aes256_decrypt
ENDIF

IF __CLASSIC
IFDEF AES_TAB
    PUBLIC  ___aes256_decrypt_tab
    defc    ___aes256_decrypt_tab = aes256_decrypt_tab
ELSE
    PUBLIC  ___aes256_decrypt
    defc    ___aes256_decrypt = aes256_decrypt
ENDIF
ENDIF
