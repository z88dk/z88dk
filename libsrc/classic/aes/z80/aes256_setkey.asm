; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes256_setkey_tab_smallc
    PUBLIC  aes256_setkey_tab
    PUBLIC  _aes256_setkey_tab
    EXTERN  asm_aes256_setkey_tab

aes256_setkey_tab:
_aes256_setkey_tab:
asm_aes256_setkey_tab_smallc:
ELSE
    PUBLIC  asm_aes256_setkey_smallc
    PUBLIC  aes256_setkey
    PUBLIC  _aes256_setkey
    EXTERN  asm_aes256_setkey

aes256_setkey:
_aes256_setkey:
asm_aes256_setkey_smallc:
ENDIF
    ld      hl, sp+4
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+2
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
IFDEF AES_TAB
    jp      asm_aes256_setkey_tab
ELSE
    jp      asm_aes256_setkey
ENDIF

IF __CLASSIC
IFDEF AES_TAB
    PUBLIC  ___aes256_setkey_tab
    defc    ___aes256_setkey_tab = aes256_setkey_tab
ELSE
    PUBLIC  ___aes256_setkey
    defc    ___aes256_setkey = aes256_setkey
ENDIF
ENDIF
