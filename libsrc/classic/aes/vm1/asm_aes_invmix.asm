; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; u = xtime(xtime(a0^a2)), v = xtime(xtime(a1^a3)), then forward mix.
;
; VM1. ld hl,sp+n is ld hl,nn / add hl,sp. djnz is
; dec b / jp nz. $18 is sub hl,de. DE walks the round keys.
; The core has no index register.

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
