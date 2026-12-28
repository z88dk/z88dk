; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; AES-256 decrypt, the inverse cipher. Nr is 14.
; Entry: HL = block, DE = context. The core does not use IX.
;
; AddRoundKey(224), InvShift, InvSub, then for rounds 13..1
; AddRoundKey, InvMix, InvShift, InvSub, then AddRoundKey(0).
;
; InvSub, InvShift, and InvMix are the AES-128 routines.
; The last round key is at offset 224. That offset is Nr times 16.

;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. ld hl,sp+n is ld hl,nn / add hl,sp.
; djnz is native. DE walks the round keys. The core does
; not use IX.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes256_decrypt_tab
    EXTERN  asm_aes_addkey
    EXTERN  asm_aes_invshift
    EXTERN  asm_aes_invsub_tab
    EXTERN  asm_aes_invmix
    EXTERN  aes_invsbox_ready
    EXTERN  aes_init_invsbox
    MACRO AES_INVSUB
    call    asm_aes_invsub_tab
    ENDM
asm_aes256_decrypt_tab:
    ld      a, (aes_invsbox_ready)
    or      a
    jp      z, aes_tab_init
ELSE
    PUBLIC  asm_aes256_decrypt
    EXTERN  asm_aes_addkey
    EXTERN  asm_aes_invshift
    EXTERN  asm_aes_invsub
    EXTERN  asm_aes_invmix
    MACRO AES_INVSUB
    call    asm_aes_invsub
    ENDM
asm_aes256_decrypt:
ENDIF
aes_tab_body:
    push    hl
    ld      hl, 224
    add     hl, de
    ld      de, hl
    pop     hl
    call    asm_aes_addkey
    push    de
    call    asm_aes_invshift
    AES_INVSUB
    pop     de
    ld      c, 13
aes256_dec_round:
    push    bc
    push    hl
    ld      hl, -32
    add     hl, de
    ld      de, hl
    pop     hl
    call    asm_aes_addkey
    push    de
    call    asm_aes_invmix
    call    asm_aes_invshift
    AES_INVSUB
    pop     de
    pop     bc
    dec     c
    jp      nz, aes256_dec_round

    push    hl
    ld      hl, -32
    add     hl, de
    ld      de, hl
    pop     hl
    jp      asm_aes_addkey

IFDEF AES_TAB
aes_tab_init:
    push    hl
    push    de
    call    aes_init_invsbox
    pop     de
    pop     hl
    jp      aes_tab_body
ENDIF
