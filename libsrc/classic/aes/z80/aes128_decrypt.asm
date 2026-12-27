; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; AES-128 decrypt, the inverse cipher (not the equivalent inverse).
; Entry: HL = block, DE = context. The core does not use IX.
;
; AddRoundKey(160), InvShift, InvSub, then for rounds 9..1
; AddRoundKey, InvMix, InvShift, InvSub, then AddRoundKey(0).
;
; Inverse affine, then the field inverse: ror2 ^ ror5 ^ ror7 ^ 0x05.
; InvShift row 3 is a left rotate by one, which undoes the forward
; left rotate by three.

;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. ld hl,sp+n is ld hl,nn / add hl,sp.
; djnz is native. DE walks the round keys. The core does
; not use IX.

    SECTION code_clib

    PUBLIC  aes128_decrypt
    PUBLIC  _aes128_decrypt
    PUBLIC  aes128_decrypt_callee
    PUBLIC  _aes128_decrypt_callee
    PUBLIC  asm_aes128_decrypt_smallc
    PUBLIC  asm_aes128_decrypt_sdcc
    PUBLIC  asm_aes128_decrypt_callee
    PUBLIC  asm_aes128_decrypt_sdcc_callee
    defc    aes128_decrypt = asm_aes128_decrypt_smallc
    defc    _aes128_decrypt = asm_aes128_decrypt_sdcc
    defc    aes128_decrypt_callee = asm_aes128_decrypt_callee
    defc    _aes128_decrypt_callee = asm_aes128_decrypt_sdcc_callee

    PUBLIC  asm_aes128_decrypt
    PUBLIC  asm_aes_invsub
    PUBLIC  asm_aes_invshift
    PUBLIC  asm_aes_invmix
    defc    asm_aes_invsub = aes_invsub
    defc    asm_aes_invshift = aes_invshift
    defc    asm_aes_invmix = aes_invmix

    EXTERN  asm_aes_gf_inv
    EXTERN  asm_aes_xtime
    EXTERN  asm_aes_addkey
    EXTERN  asm_aes_mix

asm_aes128_decrypt_smallc:
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes128_decrypt

asm_aes128_decrypt_sdcc:
    ld      hl, sp+4
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+2
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes128_decrypt

asm_aes128_decrypt_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, de
    ld      de, bc
    jp      asm_aes128_decrypt

    ; SDCC callee, right to left: ret, context, block.
    ; Same classic object as the smallc callee. No separate list.
asm_aes128_decrypt_sdcc_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, bc
    jp      asm_aes128_decrypt

asm_aes128_decrypt:
    push    hl
    ld      hl, 160
    add     hl, de
    ld      de, hl
    pop     hl
    call    asm_aes_addkey
    push    de
    call    aes_invshift
    call    aes_invsub
    pop     de
    ld      c, 9
aes_dec_round:
    push    bc
    push    hl
    ld      hl, -32
    add     hl, de
    ld      de, hl
    pop     hl
    call    asm_aes_addkey
    push    de
    call    aes_invmix
    call    aes_invshift
    call    aes_invsub
    pop     de
    pop     bc
    dec     c
    jp      nz, aes_dec_round

    push    hl
    ld      hl, -32
    add     hl, de
    ld      de, hl
    pop     hl
    jp      asm_aes_addkey

aes_invsub:
    push    hl
    ld      b, 16
aes_is_b:
    push    bc
    ld      a, (hl)
    call    aes_invsbox
    ld      (hl+), a
    pop     bc
    djnz    aes_is_b
    pop     hl
    ret

; A -> A. Tails into the field inverse, which keeps HL.
aes_invsbox:
    ld      c, a
    rrca
    rrca
    ld      b, a
    ld      a, c
    rrca
    rrca
    rrca
    rrca
    rrca
    xor     b
    ld      b, a
    ld      a, c
    rlca
    xor     b
    xor     0x05
    jp      asm_aes_gf_inv

aes_invshift:
    push    hl
    ld      de, hl
    ld      hl, 13
    add     hl, de
    ld      c, (hl)
    ld      hl, 9
    add     hl, de
    ld      a, (hl)
    ld      hl, 13
    add     hl, de
    ld      (hl), a
    ld      hl, 5
    add     hl, de
    ld      a, (hl)
    ld      hl, 9
    add     hl, de
    ld      (hl), a
    ld      hl, 1
    add     hl, de
    ld      a, (hl)
    ld      hl, 5
    add     hl, de
    ld      (hl), a
    ld      hl, 1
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
    ld      hl, 7
    add     hl, de
    ld      a, (hl)
    ld      hl, 3
    add     hl, de
    ld      (hl), a
    ld      hl, 11
    add     hl, de
    ld      a, (hl)
    ld      hl, 7
    add     hl, de
    ld      (hl), a
    ld      hl, 15
    add     hl, de
    ld      a, (hl)
    ld      hl, 11
    add     hl, de
    ld      (hl), a
    ld      hl, 15
    add     hl, de
    ld      (hl), c
    pop     hl
    ret

; u = xtime(xtime(a0^a2)), v = xtime(xtime(a1^a3)), then forward mix.
aes_invmix:
    push    hl
    ld      b, 4
aes_im_col:
    push    bc
    ld      a, (hl+)
    ld      e, a
    ld      a, (hl+)
    ld      d, a
    ld      a, (hl+)
    xor     e
    call    asm_aes_xtime
    call    asm_aes_xtime
    ld      c, a
    ld      a, (hl)
    xor     d
    call    asm_aes_xtime
    call    asm_aes_xtime
    ld      b, a
    ld      a, (hl)
    xor     b
    ld      (hl-), a
    ld      a, (hl)
    xor     c
    ld      (hl-), a
    ld      a, (hl)
    xor     b
    ld      (hl-), a
    ld      a, (hl)
    xor     c
    ld      (hl), a
    inc     hl
    inc     hl
    inc     hl
    inc     hl
    pop     bc
    dec     b
    jp      nz, aes_im_col

    pop     hl
    jp      asm_aes_mix


IF __CLASSIC
    PUBLIC  ___aes128_decrypt
    defc    ___aes128_decrypt = aes128_decrypt
ENDIF
