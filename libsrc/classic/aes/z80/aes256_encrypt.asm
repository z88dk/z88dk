; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes256_encrypt_tab_smallc
    PUBLIC  aes256_encrypt_tab
    PUBLIC  _aes256_encrypt_tab
    EXTERN  asm_aes256_encrypt_tab

aes256_encrypt_tab:
_aes256_encrypt_tab:
asm_aes256_encrypt_tab_smallc:
ELSE
    PUBLIC  asm_aes256_encrypt_smallc
    PUBLIC  aes256_encrypt
    PUBLIC  _aes256_encrypt
    EXTERN  asm_aes256_encrypt

aes256_encrypt:
_aes256_encrypt:
asm_aes256_encrypt_smallc:
ENDIF
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
IFDEF AES_TAB
    jp      asm_aes256_encrypt_tab
ELSE
    jp      asm_aes256_encrypt
ENDIF

IF __CLASSIC
IFDEF AES_TAB
    PUBLIC  ___aes256_encrypt_tab
    defc    ___aes256_encrypt_tab = aes256_encrypt_tab
ELSE
    PUBLIC  ___aes256_encrypt
    defc    ___aes256_encrypt = aes256_encrypt
ENDIF
ENDIF
