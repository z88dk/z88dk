; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; AES-128 key schedule into a 176-byte caller context.
; Entry: HL = context, DE = 16-byte key. No IX. No static state.
;
; A 10-byte stack frame holds the word temp, rcon, phase, count, and
; the write pointer. ld de,sp+n addresses a byte. ld hl,(de) reads
; a word and ld (de),hl writes one. A negative offset is
; ld hl,nn / add hl,sp, because LDSI is unsigned.
;

;
; 8085. DE is free at each frame access, so the address is
; ld de,sp+n and a word is ld hl,(de) or ld (de),hl. LDSI
; is unsigned, so the frame opens with ld hl,-10 / add hl,sp.
; The core does not use IX.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes128_setkey_tab
    EXTERN  asm_aes_sbox_tab
    EXTERN  asm_aes_xtime
    EXTERN  aes_sbox_ready
    EXTERN  aes_init_sbox
    MACRO AES_SBOX
    call    asm_aes_sbox_tab
    ENDM
asm_aes128_setkey_tab:
    ld      a, (aes_sbox_ready)
    or      a
    jp      z, aes_tab_init
ELSE
    PUBLIC  asm_aes128_setkey
    EXTERN  asm_aes_sbox
    EXTERN  asm_aes_xtime
    MACRO AES_SBOX
    call    asm_aes_sbox
    ENDM
asm_aes128_setkey:
ENDIF
aes_tab_body:
    ld      b, 16
aes_sk_copy:
    ld      a, (de+)
    ld      (hl+), a
    djnz    aes_sk_copy

    ld      bc, hl
    ld      hl, -10
    add     hl, sp
    ld      sp, hl
    ld      de, sp+4
    ld      a, 1
    ld      (de+), a
    xor     a
    ld      (de+), a
    ld      a, 40
    ld      (de), a
    ld      de, sp+8
    ld      hl, bc
    ld      (de), hl

aes85_sk_word:
    ld      de, sp+8
    ld      hl, (de)
    ld      bc, hl
    ld      de, -4
    add     hl, de
    ld      de, sp+0
    ld      a, (hl+)
    ld      (de+), a
    ld      a, (hl+)
    ld      (de+), a
    ld      a, (hl+)
    ld      (de+), a
    ld      a, (hl)
    ld      (de), a

    ld      de, sp+5
    ld      a, (de)
    or      a
    jp      nz, aes85_sk_apply

    ld      de, sp+0
    ld      a, (de)
    ld      de, sp+7
    ld      (de), a
    ld      de, sp+1
    ld      a, (de)
    AES_SBOX
    ld      c, a
    ld      de, sp+4
    ld      a, (de)
    xor     c
    ld      de, sp+0
    ld      (de), a
    ld      de, sp+2
    ld      a, (de)
    AES_SBOX
    ld      de, sp+1
    ld      (de), a
    ld      de, sp+3
    ld      a, (de)
    AES_SBOX
    ld      de, sp+2
    ld      (de), a
    ld      de, sp+7
    ld      a, (de)
    AES_SBOX
    ld      de, sp+3
    ld      (de), a
    ld      de, sp+4
    ld      a, (de)
    call    asm_aes_xtime
    ld      (de), a

aes85_sk_apply:
    ld      de, sp+8
    ld      hl, (de)
    ld      bc, hl
    ld      de, -16
    add     hl, de
    ld      de, sp+0
    ld      a, (de+)
    xor     (hl+)
    ld      (bc), a
    inc     bc
    ld      a, (de+)
    xor     (hl+)
    ld      (bc), a
    inc     bc
    ld      a, (de+)
    xor     (hl+)
    ld      (bc), a
    inc     bc
    ld      a, (de)
    xor     (hl)
    ld      (bc), a
    inc     bc
    ld      de, sp+8
    ld      hl, bc
    ld      (de), hl

    ld      de, sp+5
    ld      a, (de)
    inc     a
    and     3
    ld      (de+), a
    ld      a, (de)
    dec     a
    ld      (de), a
    jp      nz, aes85_sk_word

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
