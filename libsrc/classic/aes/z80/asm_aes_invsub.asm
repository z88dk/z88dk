; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; InvSubBytes. Sixteen bytes through the inverse sbox. HL comes back.
;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. ld hl,sp+n is ld hl,nn / add hl,sp.
; djnz is native. DE walks the round keys. The core does
; not use IX.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes_invsub_tab
    EXTERN  asm_aes_invsbox_tab
    MACRO AES_INVSBOX
    call    asm_aes_invsbox_tab
    ENDM
asm_aes_invsub_tab:
ELSE
    PUBLIC  asm_aes_invsub
    EXTERN  asm_aes_invsbox
    MACRO AES_INVSBOX
    call    asm_aes_invsbox
    ENDM
asm_aes_invsub:
ENDIF
    push    hl
    ld      b, 16
aes_is_b:
    push    bc
    ld      a, (hl)
    AES_INVSBOX
    ld      (hl+), a
    pop     bc
    djnz    aes_is_b
    pop     hl
    ret
