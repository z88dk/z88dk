;
; AES-128 encrypt. Entry: HL = block, DE = context. The block is
; updated in place. DE walks the round keys. HL is preserved by every
; step. The core does not use IX.
;
; smallc stack, low address first: ret, block, ctx.
; sdccdecl stack: ret, ctx, block.
;
; FIPS-197 C.1: 00..0f / 0011..ff -> 69c4e0d86a7b0430d8cdb78070b4c55a.

    SECTION code_clib

    PUBLIC  aes128_encrypt
    PUBLIC  _aes128_encrypt
    PUBLIC  aes128_encrypt_callee
    PUBLIC  _aes128_encrypt_callee
    PUBLIC  aes128_encrypt_sdcc
    PUBLIC  _aes128_encrypt_sdcc
    PUBLIC  asm_aes128_encrypt
    PUBLIC  asm_aes_addkey
    PUBLIC  asm_aes_mix

    EXTERN  asm_aes_sbox
    EXTERN  asm_aes_xtime

aes128_encrypt:
_aes128_encrypt:
IF __CPU_8085__
    ld      de, sp+4
    ld      hl, (de)
    ld      bc, hl
    ld      de, sp+2
    ld      hl, (de)
    ld      de, bc
    jp      asm_aes128_encrypt
ELSE
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes128_encrypt
ENDIF

aes128_encrypt_sdcc:
_aes128_encrypt_sdcc:
IF __CPU_8085__
    ld      de, sp+2
    ld      hl, (de)
    ld      bc, hl
    ld      de, sp+4
    ld      hl, (de)
    ld      de, bc
    jp      asm_aes128_encrypt
ELSE
    ld      hl, sp+4
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+2
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes128_encrypt
ENDIF

aes128_encrypt_callee:
_aes128_encrypt_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, de
    ld      de, bc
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
IF __CPU_8085__
    ld      bc, hl
    ld      hl, -4
    add     hl, sp
    ld      sp, hl
    ld      de, sp+0
    ld      hl, bc
    ld      a, (hl+)
    ld      (de+), a
    ld      a, (hl+)
    ld      (de+), a
    ld      a, (hl+)
    ld      (de+), a
    ld      a, (hl)
    ld      (de), a
    ld      de, sp+0
    ld      a, (de+)
    ld      l, a
    ld      a, (de+)
    xor     l
    ld      l, a
    ld      a, (de+)
    xor     l
    ld      l, a
    ld      a, (de)
    xor     l
    ld      h, a
    ld      de, sp+0
    ld      a, (de+)
    ld      l, a
    ld      a, (de)
    xor     l
    call    asm_aes_xtime
    xor     l
    xor     h
    ld      (bc), a
    inc     bc
    ld      de, sp+1
    ld      a, (de+)
    ld      l, a
    ld      a, (de)
    xor     l
    call    asm_aes_xtime
    xor     l
    xor     h
    ld      (bc), a
    inc     bc
    ld      de, sp+2
    ld      a, (de+)
    ld      l, a
    ld      a, (de)
    xor     l
    call    asm_aes_xtime
    xor     l
    xor     h
    ld      (bc), a
    inc     bc
    ld      de, sp+3
    ld      a, (de)
    ld      l, a
    ld      de, sp+0
    ld      a, (de)
    xor     l
    call    asm_aes_xtime
    xor     l
    xor     h
    ld      (bc), a
    inc     bc
    ld      hl, 4
    add     hl, sp
    ld      sp, hl
    ld      hl, bc
    ret
ELSE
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
ENDIF

IF __CLASSIC
    PUBLIC  ___aes128_encrypt
    PUBLIC  ___aes128_encrypt_sdcc
    defc    ___aes128_encrypt = aes128_encrypt
    defc    ___aes128_encrypt_sdcc = aes128_encrypt_sdcc
ENDIF
