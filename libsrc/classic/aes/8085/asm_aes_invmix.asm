; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; u = xtime(xtime(a0^a2)), v = xtime(xtime(a1^a3)), then forward mix.
;
; 8085. The caller-cleanup shim uses ld de,sp+n / ld hl,(de)
; while DE is dead. InvMix calls the forward mix. rl de and
; sra hl are not the inverse step. DE walks the round keys.

    SECTION code_clib

    PUBLIC  asm_aes_invmix
    EXTERN  asm_aes_xtime
    EXTERN  asm_aes_mix

asm_aes_invmix:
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
