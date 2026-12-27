; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; AES-128 encrypt. Entry: HL = block, DE = context. The block is
; updated in place. DE walks the round keys. HL is preserved by every
; step. The core does not use IX.
;
; smallc stack, low address first: ret, block, ctx.
; sdccdecl stack: ret, ctx, block.
;
; FIPS-197 C.1: 00..0f / 0011..ff -> 69c4e0d86a7b0430d8cdb78070b4c55a.

;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. ld hl,sp+n is ld hl,nn / add hl,sp.
; djnz is native. DE walks the round keys. The core does
; not use IX.

    SECTION code_clib

    PUBLIC  aes128_encrypt
    PUBLIC  _aes128_encrypt
    PUBLIC  aes128_encrypt_callee
    PUBLIC  _aes128_encrypt_callee
    PUBLIC  asm_aes128_encrypt_smallc
    PUBLIC  asm_aes128_encrypt_sdcc
    PUBLIC  asm_aes128_encrypt_callee
    PUBLIC  asm_aes128_encrypt_sdcc_callee
    defc    aes128_encrypt = asm_aes128_encrypt_smallc
    defc    _aes128_encrypt = asm_aes128_encrypt_sdcc
    defc    aes128_encrypt_callee = asm_aes128_encrypt_callee
    defc    _aes128_encrypt_callee = asm_aes128_encrypt_sdcc_callee

    PUBLIC  asm_aes128_encrypt
    PUBLIC  asm_aes_addkey
    PUBLIC  asm_aes_mix
    PUBLIC  asm_aes_subbytes
    PUBLIC  asm_aes_shiftrows
    defc    asm_aes_subbytes = aes_sub
    defc    asm_aes_shiftrows = aes_shift

    EXTERN  asm_aes_sbox
    EXTERN  asm_aes_xtime

asm_aes128_encrypt_smallc:
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes128_encrypt

asm_aes128_encrypt_sdcc:
    ld      hl, sp+4
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+2
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes128_encrypt

asm_aes128_encrypt_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, de
    ld      de, bc
    jp      asm_aes128_encrypt

    ; SDCC callee, right to left: ret, context, block.
    ; Same classic object as the smallc callee. No separate list.
asm_aes128_encrypt_sdcc_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, bc
    jp      asm_aes128_encrypt

asm_aes128_encrypt:
    call    asm_aes_addkey
    ld      c, 9
aes_enc_round:
    push    bc
    push    de
    call    aes_sub
    call    aes_shift
    call    asm_aes_mix
    pop     de
    call    asm_aes_addkey
    pop     bc
    dec     c
    jp      nz, aes_enc_round

    push    de
    call    aes_sub
    call    aes_shift
    pop     de
    jp      asm_aes_addkey

; HL = block, DE = key. XOR 16 bytes. HL comes back. DE advances by 16.
asm_aes_addkey:
    push    hl
    ld      b, 16
aes_add_b:
    ld      a, (de+)
    xor     (hl)
    ld      (hl+), a
    djnz    aes_add_b
    pop     hl
    ret

aes_sub:
    push    hl
    ld      b, 16
aes_sub_b:
    push    bc
    ld      a, (hl)
    call    asm_aes_sbox
    ld      (hl+), a
    pop     bc
    djnz    aes_sub_b
    pop     hl
    ret

; Column-major ShiftRows. Row 2 is two swaps.
aes_shift:
    push    hl
    ld      de, hl
    ld      hl, 1
    add     hl, de
    ld      c, (hl)
    ld      hl, 5
    add     hl, de
    ld      a, (hl)
    ld      hl, 1
    add     hl, de
    ld      (hl), a
    ld      hl, 9
    add     hl, de
    ld      a, (hl)
    ld      hl, 5
    add     hl, de
    ld      (hl), a
    ld      hl, 13
    add     hl, de
    ld      a, (hl)
    ld      hl, 9
    add     hl, de
    ld      (hl), a
    ld      hl, 13
    add     hl, de
    ld      (hl), c
    ld      hl, 2
    add     hl, de
    ld      c, (hl)
    ld      hl, 10
    add     hl, de
    ld      a, (hl)
    ld      (hl), c
    ld      hl, 2
    add     hl, de
    ld      (hl), a
    ld      hl, 6
    add     hl, de
    ld      c, (hl)
    ld      hl, 14
    add     hl, de
    ld      a, (hl)
    ld      (hl), c
    ld      hl, 6
    add     hl, de
    ld      (hl), a
    ld      hl, 3
    add     hl, de
    ld      c, (hl)
    ld      hl, 15
    add     hl, de
    ld      a, (hl)
    ld      hl, 3
    add     hl, de
    ld      (hl), a
    ld      hl, 11
    add     hl, de
    ld      a, (hl)
    ld      hl, 15
    add     hl, de
    ld      (hl), a
    ld      hl, 7
    add     hl, de
    ld      a, (hl)
    ld      hl, 11
    add     hl, de
    ld      (hl), a
    ld      hl, 7
    add     hl, de
    ld      (hl), c
    pop     hl
    ret

; Four columns. HL comes back as the block base.
asm_aes_mix:
    push    hl
    call    aes_mixcol
    call    aes_mixcol
    call    aes_mixcol
    call    aes_mixcol
    pop     hl
    ret

; One column at HL. Returns HL = HL+4.
; Stack: a0, a1, a2, a3, t, pad. t = a0^a1^a2^a3.
; p0 = a0 ^ t ^ xtime(a0^a1), and the same cycle. p3 uses a3^a0.
aes_mixcol:
    ld      bc, hl
    ld      de, hl
    ld      hl, -6
    add     hl, sp
    ld      sp, hl
    ld      hl, sp+0
    ld      a, (de+)
    ld      (hl+), a
    ld      a, (de+)
    ld      (hl+), a
    ld      a, (de+)
    ld      (hl+), a
    ld      a, (de)
    ld      (hl), a
    ld      hl, sp+0
    ld      a, (hl+)
    xor     (hl+)
    xor     (hl+)
    xor     (hl)
    ld      hl, sp+4
    ld      (hl), a
    ld      hl, sp+0
    ld      a, (hl+)
    xor     (hl)
    call    asm_aes_xtime
    ld      hl, sp+0
    xor     (hl)
    ld      hl, sp+4
    xor     (hl)
    ld      hl, bc
    ld      (hl), a
    ld      hl, sp+1
    ld      a, (hl+)
    xor     (hl)
    call    asm_aes_xtime
    ld      hl, sp+1
    xor     (hl)
    ld      hl, sp+4
    xor     (hl)
    ld      hl, 1
    add     hl, bc
    ld      (hl), a
    ld      hl, sp+2
    ld      a, (hl+)
    xor     (hl)
    call    asm_aes_xtime
    ld      hl, sp+2
    xor     (hl)
    ld      hl, sp+4
    xor     (hl)
    ld      hl, 2
    add     hl, bc
    ld      (hl), a
    ld      hl, sp+3
    ld      a, (hl)
    ld      hl, sp+0
    xor     (hl)
    call    asm_aes_xtime
    ld      hl, sp+3
    xor     (hl)
    ld      hl, sp+4
    xor     (hl)
    ld      hl, 3
    add     hl, bc
    ld      (hl), a
    ld      hl, 6
    add     hl, sp
    ld      sp, hl
    ld      hl, 4
    add     hl, bc
    ret


IF __CLASSIC
    PUBLIC  ___aes128_encrypt
    defc    ___aes128_encrypt = aes128_encrypt
ENDIF
