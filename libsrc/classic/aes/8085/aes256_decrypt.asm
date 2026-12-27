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
; 8085. The caller-cleanup shim uses ld de,sp+n / ld hl,(de)
; while DE is dead. InvMix calls the forward mix. rl de and
; sra hl are not the inverse step. DE walks the round keys.

    SECTION code_clib

    PUBLIC  aes256_decrypt
    PUBLIC  _aes256_decrypt
    PUBLIC  aes256_decrypt_callee
    PUBLIC  _aes256_decrypt_callee
    PUBLIC  asm_aes256_decrypt_smallc
    PUBLIC  asm_aes256_decrypt_sdcc
    PUBLIC  asm_aes256_decrypt_callee
    PUBLIC  asm_aes256_decrypt_sdcc_callee
    defc    aes256_decrypt = asm_aes256_decrypt_smallc
    defc    _aes256_decrypt = asm_aes256_decrypt_sdcc
    defc    aes256_decrypt_callee = asm_aes256_decrypt_callee
    defc    _aes256_decrypt_callee = asm_aes256_decrypt_sdcc_callee

    PUBLIC  asm_aes256_decrypt

    EXTERN  asm_aes_addkey
    EXTERN  asm_aes_invsub
    EXTERN  asm_aes_invshift
    EXTERN  asm_aes_invmix

asm_aes256_decrypt_smallc:
    ld      de, sp+4
    ld      hl, (de)
    ld      bc, hl
    ld      de, sp+2
    ld      hl, (de)
    ld      de, bc
    jp      asm_aes256_decrypt

asm_aes256_decrypt_sdcc:
    ld      de, sp+2
    ld      hl, (de)
    ld      bc, hl
    ld      de, sp+4
    ld      hl, (de)
    ld      de, bc
    jp      asm_aes256_decrypt

asm_aes256_decrypt_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, de
    ld      de, bc
    jp      asm_aes256_decrypt

    ; SDCC callee, right to left: ret, context, block.
    ; Same classic object as the smallc callee. No separate list.
asm_aes256_decrypt_sdcc_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, bc
    jp      asm_aes256_decrypt

asm_aes256_decrypt:
    push    hl
    ld      hl, 224
    add     hl, de
    ld      de, hl
    pop     hl
    call    asm_aes_addkey
    push    de
    call    asm_aes_invshift
    call    asm_aes_invsub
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
    call    asm_aes_invsub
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
