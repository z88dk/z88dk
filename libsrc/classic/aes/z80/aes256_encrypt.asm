; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; AES-256 encrypt. Nr is 14. Entry: HL = block, DE = context. The block is
; updated in place. DE walks the round keys. HL is preserved by every
; step. The core does not use IX.
;
; smallc stack, low address first: ret, block, ctx.
; sdccdecl stack: ret, ctx, block.
;
; FIPS-197 C.3: 0001..1f / 0011..ff -> 8ea2b7ca516745bfeafc49904b496089.

;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. ld hl,sp+n is ld hl,nn / add hl,sp.
; djnz is native. DE walks the round keys. The core does
; not use IX.

    SECTION code_clib

    PUBLIC  aes256_encrypt
    PUBLIC  _aes256_encrypt
    PUBLIC  aes256_encrypt_callee
    PUBLIC  _aes256_encrypt_callee
    PUBLIC  asm_aes256_encrypt_smallc
    PUBLIC  asm_aes256_encrypt_sdcc
    PUBLIC  asm_aes256_encrypt_callee
    PUBLIC  asm_aes256_encrypt_sdcc_callee
    defc    aes256_encrypt = asm_aes256_encrypt_smallc
    defc    _aes256_encrypt = asm_aes256_encrypt_sdcc
    defc    aes256_encrypt_callee = asm_aes256_encrypt_callee
    defc    _aes256_encrypt_callee = asm_aes256_encrypt_sdcc_callee

    PUBLIC  asm_aes256_encrypt

    EXTERN  asm_aes_addkey
    EXTERN  asm_aes_subbytes
    EXTERN  asm_aes_shiftrows
    EXTERN  asm_aes_mix

asm_aes256_encrypt_smallc:
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes256_encrypt

asm_aes256_encrypt_sdcc:
    ld      hl, sp+4
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+2
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, bc
    jp      asm_aes256_encrypt

asm_aes256_encrypt_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, de
    ld      de, bc
    jp      asm_aes256_encrypt

    ; SDCC callee, right to left: ret, context, block.
    ; Same classic object as the smallc callee. No separate list.
asm_aes256_encrypt_sdcc_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, bc
    jp      asm_aes256_encrypt

asm_aes256_encrypt:
    call    asm_aes_addkey
    ld      c, 13
aes256_enc_round:
    push    bc
    push    de
    call    asm_aes_subbytes
    call    asm_aes_shiftrows
    call    asm_aes_mix
    pop     de
    call    asm_aes_addkey
    pop     bc
    dec     c
    jp      nz, aes256_enc_round

    push    de
    call    asm_aes_subbytes
    call    asm_aes_shiftrows
    pop     de
    jp      asm_aes_addkey
