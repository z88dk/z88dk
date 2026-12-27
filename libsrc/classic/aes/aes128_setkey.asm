;
; AES-128 key schedule into a 176-byte caller context.
; Entry: HL = context, DE = 16-byte key. No IX. No static state.
;
; A 10-byte stack frame holds the word temp, rcon, phase, count, and
; the write pointer. 8085 addresses that frame with ld de,sp+n and
; reads words with ld hl,(de). Other CPUs use ld hl,sp+n. A negative
; offset is ld hl,nn / add hl,sp. 8085 LDSI is unsigned, so sp-n is
; not that sugar.
;
; smallc stack, low address first: ret, key, ctx.
; sdccdecl stack: ret, ctx, key.

    SECTION code_clib

    PUBLIC  aes128_setkey
    PUBLIC  _aes128_setkey
    PUBLIC  aes128_setkey_callee
    PUBLIC  _aes128_setkey_callee
    PUBLIC  aes128_setkey_sdcc
    PUBLIC  _aes128_setkey_sdcc
    PUBLIC  asm_aes128_setkey

    EXTERN  asm_aes_sbox
    EXTERN  asm_aes_xtime

aes128_setkey:
_aes128_setkey:
IF __CPU_8085__
    ld      de, sp+2
    ld      hl, (de)
    ld      bc, hl
    ld      de, sp+4
    ld      hl, (de)
    ld      de, bc
    jp      asm_aes128_setkey
ELSE
    ld      hl, sp+4
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+2
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes128_setkey
ENDIF

aes128_setkey_sdcc:
_aes128_setkey_sdcc:
IF __CPU_8085__
    ld      de, sp+4
    ld      hl, (de)
    ld      bc, hl
    ld      de, sp+2
    ld      hl, (de)
    ld      de, bc
    jp      asm_aes128_setkey
ELSE
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes128_setkey
ENDIF

aes128_setkey_callee:
_aes128_setkey_callee:
    pop     hl
    pop     de
    pop     bc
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
IF __CPU_8085__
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
    call    asm_aes_sbox
    ld      c, a
    ld      de, sp+4
    ld      a, (de)
    xor     c
    ld      de, sp+0
    ld      (de), a
    ld      de, sp+2
    ld      a, (de)
    call    asm_aes_sbox
    ld      de, sp+1
    ld      (de), a
    ld      de, sp+3
    ld      a, (de)
    call    asm_aes_sbox
    ld      de, sp+2
    ld      (de), a
    ld      de, sp+7
    ld      a, (de)
    call    asm_aes_sbox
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
ELSE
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
ENDIF

IF __CLASSIC
    PUBLIC  ___aes128_setkey
    PUBLIC  ___aes128_setkey_sdcc
    defc    ___aes128_setkey = aes128_setkey
    defc    ___aes128_setkey_sdcc = aes128_setkey_sdcc
ENDIF
