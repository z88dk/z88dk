; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; AES-128 key schedule into a 176-byte caller context.
; Entry: HL = context, DE = 16-byte key. No IX. No static state.
;
; A 10-byte stack frame holds the word temp, rcon, phase, count, and
; the write pointer. ld hl,sp+n addresses that frame. A negative
; offset is ld hl,nn / add hl,sp. That add writes C.
;
; smallc stack, low address first: ret, key, ctx.
; sdccdecl stack: ret, ctx, key.

;
; 8080. ld hl,sp+n is ld hl,nn / add hl,sp and writes C.
; djnz is dec b / jp nz. (hl+) and (de+) are the byte plus
; the increment. The core has no index register.

    SECTION code_clib

    PUBLIC  aes128_setkey
    PUBLIC  _aes128_setkey
    PUBLIC  aes128_setkey_callee
    PUBLIC  _aes128_setkey_callee
    PUBLIC  asm_aes128_setkey_smallc
    PUBLIC  asm_aes128_setkey_sdcc
    PUBLIC  asm_aes128_setkey_callee
    PUBLIC  asm_aes128_setkey_sdcc_callee
    defc    aes128_setkey = asm_aes128_setkey_smallc
    defc    _aes128_setkey = asm_aes128_setkey_sdcc
    defc    aes128_setkey_callee = asm_aes128_setkey_callee
    defc    _aes128_setkey_callee = asm_aes128_setkey_sdcc_callee

    PUBLIC  asm_aes128_setkey

    EXTERN  asm_aes_sbox
    EXTERN  asm_aes_xtime

asm_aes128_setkey_smallc:
    ld      hl, sp+4
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+2
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes128_setkey

asm_aes128_setkey_sdcc:
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes128_setkey

asm_aes128_setkey_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, bc
    jp      asm_aes128_setkey

    ; SDCC callee, right to left: ret, context, key.
    ; Same classic object as the smallc callee. No separate list.
asm_aes128_setkey_sdcc_callee:
    pop     hl
    pop     bc
    pop     de
    push    hl
    ld      hl, bc
    jp      asm_aes128_setkey

asm_aes128_setkey:
    ld      b, 16
aes_sk_copy:
    ld      a, (de+)
    ld      (hl+), a
    djnz    aes_sk_copy

    ld      bc, hl
    ld      hl, -10
    add     hl, sp
    ld      sp, hl
    ld      hl, sp+4
    ld      (hl), 1
    ld      hl, sp+5
    ld      (hl), 0
    ld      hl, sp+6
    ld      (hl), 40
    ld      hl, sp+8
    ld      (hl), c
    inc     hl
    ld      (hl), b

aes_sk_word:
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
    jp      nz, aes_sk_apply

    ld      hl, sp+0
    ld      a, (hl)
    ld      hl, sp+7
    ld      (hl), a
    ld      hl, sp+1
    ld      a, (hl)
    call    asm_aes_sbox
    ld      hl, sp+4
    xor     (hl)
    ld      hl, sp+0
    ld      (hl), a
    ld      hl, sp+2
    ld      a, (hl)
    call    asm_aes_sbox
    ld      hl, sp+1
    ld      (hl), a
    ld      hl, sp+3
    ld      a, (hl)
    call    asm_aes_sbox
    ld      hl, sp+2
    ld      (hl), a
    ld      hl, sp+7
    ld      a, (hl)
    call    asm_aes_sbox
    ld      hl, sp+3
    ld      (hl), a
    ld      hl, sp+4
    ld      a, (hl)
    call    asm_aes_xtime
    ld      (hl), a

aes_sk_apply:
    ld      hl, sp+8
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, -16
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
    and     3
    ld      (hl), a
    ld      hl, sp+6
    dec     (hl)
    jp      nz, aes_sk_word

    ld      hl, 10
    add     hl, sp
    ld      sp, hl
    ret


IF __CLASSIC
    PUBLIC  ___aes128_setkey
    defc    ___aes128_setkey = aes128_setkey
ENDIF
