; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; SubBytes. Sixteen bytes through the sbox. HL comes back.
;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. ld hl,sp+n is ld hl,nn / add hl,sp.
; djnz is native. DE walks the round keys. The core does
; not use IX.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes_subbytes_tab
    EXTERN  asm_aes_sbox_tab
    MACRO AES_SBOX
    call    asm_aes_sbox_tab
    ENDM
asm_aes_subbytes_tab:
ELSE
    PUBLIC  asm_aes_subbytes
    EXTERN  asm_aes_sbox
    MACRO AES_SBOX
    call    asm_aes_sbox
    ENDM
asm_aes_subbytes:
ENDIF
    push    hl
    ld      b, 16
aes_sub_b:
    push    bc
    ld      a, (hl)
    AES_SBOX
    ld      (hl+), a
    pop     bc
    djnz    aes_sub_b
    pop     hl
    ret
