; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; AES-256 key schedule into a 240-byte caller context.
; Nk is 8. Phase is the word index mod 8. Phase 0 is RotWord,
; SubWord, and Rcon. Phase 4 is SubWord only. The context holds
; 15 round keys, so Nr is 14.
; Entry: HL = context, DE = 32-byte key. No IX. No static state.
;
; A 10-byte stack frame holds the word temp, rcon, phase, count, and
; the write pointer. ld hl,sp+n addresses that frame. A negative
; offset is ld hl,nn / add hl,sp. That add writes C.
;

;
; 8080. ld hl,sp+n is ld hl,nn / add hl,sp and writes C.
; djnz is dec b / jp nz. (hl+) and (de+) are the byte plus
; the increment. The core has no index register.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes256_setkey_tab
    EXTERN  asm_aes_sbox_tab
    EXTERN  asm_aes_xtime
    EXTERN  aes_sbox_ready
    EXTERN  aes_init_sbox
    MACRO AES_SBOX
    call    asm_aes_sbox_tab
    ENDM
asm_aes256_setkey_tab:
    ld      a, (aes_sbox_ready)
    or      a
    jp      z, aes_tab_init
ELSE
    PUBLIC  asm_aes256_setkey
    EXTERN  asm_aes_sbox
    EXTERN  asm_aes_xtime
    MACRO AES_SBOX
    call    asm_aes_sbox
    ENDM
asm_aes256_setkey:
ENDIF
aes_tab_body:
    ld      b, 32
aes256_sk_copy:
    ld      a, (de+)
    ld      (hl+), a
    djnz    aes256_sk_copy

    ld      bc, hl
    ld      hl, -10
    add     hl, sp
    ld      sp, hl
    ld      hl, sp+4
    ld      (hl), 1
    ld      hl, sp+5
    ld      (hl), 0
    ld      hl, sp+6
    ld      (hl), 52
    ld      hl, sp+8
    ld      (hl), c
    inc     hl
    ld      (hl), b

aes256_sk_word:
    ld      hl, sp+8
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, -4
    add     hl, de
    ld      a, (hl+)
    ld      bc, hl
    ld      hl, sp+0
    ld      (hl), a
    ld      hl, bc
    ld      a, (hl+)
    ld      bc, hl
    ld      hl, sp+1
    ld      (hl), a
    ld      hl, bc
    ld      a, (hl+)
    ld      bc, hl
    ld      hl, sp+2
    ld      (hl), a
    ld      hl, bc
    ld      a, (hl)
    ld      hl, sp+3
    ld      (hl), a

    ld      hl, sp+5
    ld      a, (hl)
    or      a
    jp      z, aes256_sk_rot
    cp      4
    jp      nz, aes256_sk_apply
    ld      hl, sp+0
    ld      a, (hl)
    AES_SBOX
    ld      hl, sp+0
    ld      (hl), a
    ld      hl, sp+1
    ld      a, (hl)
    AES_SBOX
    ld      hl, sp+1
    ld      (hl), a
    ld      hl, sp+2
    ld      a, (hl)
    AES_SBOX
    ld      hl, sp+2
    ld      (hl), a
    ld      hl, sp+3
    ld      a, (hl)
    AES_SBOX
    ld      hl, sp+3
    ld      (hl), a
    jp      aes256_sk_apply

aes256_sk_rot:

    ld      hl, sp+0
    ld      a, (hl)
    ld      hl, sp+7
    ld      (hl), a
    ld      hl, sp+1
    ld      a, (hl)
    AES_SBOX
    ld      hl, sp+4
    xor     (hl)
    ld      hl, sp+0
    ld      (hl), a
    ld      hl, sp+2
    ld      a, (hl)
    AES_SBOX
    ld      hl, sp+1
    ld      (hl), a
    ld      hl, sp+3
    ld      a, (hl)
    AES_SBOX
    ld      hl, sp+2
    ld      (hl), a
    ld      hl, sp+7
    ld      a, (hl)
    AES_SBOX
    ld      hl, sp+3
    ld      (hl), a
    ld      hl, sp+4
    ld      a, (hl)
    call    asm_aes_xtime
    ld      (hl), a

aes256_sk_apply:
    ld      hl, sp+8
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, -32
    add     hl, de
    ld      a, (hl+)
    ld      bc, hl
    ld      hl, sp+0
    xor     (hl)
    ld      (de+), a
    ld      hl, bc
    ld      a, (hl+)
    ld      bc, hl
    ld      hl, sp+1
    xor     (hl)
    ld      (de+), a
    ld      hl, bc
    ld      a, (hl+)
    ld      bc, hl
    ld      hl, sp+2
    xor     (hl)
    ld      (de+), a
    ld      hl, bc
    ld      a, (hl)
    ld      hl, sp+3
    xor     (hl)
    ld      (de+), a
    ld      hl, sp+8
    ld      (hl+), e
    ld      (hl), d

    ld      hl, sp+5
    ld      a, (hl)
    inc     a
    and     7
    ld      (hl), a
    ld      hl, sp+6
    dec     (hl)
    jp      nz, aes256_sk_word

    ld      hl, 10
    add     hl, sp
    ld      sp, hl
    ret

IFDEF AES_TAB
aes_tab_init:
    push    hl
    push    de
    call    aes_init_sbox
    pop     de
    pop     hl
    jp      aes_tab_body
ENDIF
