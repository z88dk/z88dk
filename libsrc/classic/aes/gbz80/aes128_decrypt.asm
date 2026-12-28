; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes128_decrypt_tab_smallc
    PUBLIC  aes128_decrypt_tab
    PUBLIC  _aes128_decrypt_tab
    EXTERN  asm_aes128_decrypt_tab

aes128_decrypt_tab:
_aes128_decrypt_tab:
asm_aes128_decrypt_tab_smallc:
ELSE
    PUBLIC  asm_aes128_decrypt_smallc
    PUBLIC  aes128_decrypt
    PUBLIC  _aes128_decrypt
    EXTERN  asm_aes128_decrypt

aes128_decrypt:
_aes128_decrypt:
asm_aes128_decrypt_smallc:
ENDIF
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
IFDEF AES_TAB
    jp      asm_aes128_decrypt_tab
ELSE
    jp      asm_aes128_decrypt
ENDIF

IF __CLASSIC
IFDEF AES_TAB
    PUBLIC  ___aes128_decrypt_tab
    defc    ___aes128_decrypt_tab = aes128_decrypt_tab
ELSE
    PUBLIC  ___aes128_decrypt
    defc    ___aes128_decrypt = aes128_decrypt
ENDIF
ENDIF
