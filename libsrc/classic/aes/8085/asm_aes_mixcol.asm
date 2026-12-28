; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; One column at HL. Returns HL = HL+4.
; Stack: a0, a1, a2, a3, t, pad. t = a0^a1^a2^a3.
; p0 = a0 ^ t ^ xtime(a0^a1), and the same cycle. p3 uses a3^a0.
;
; 8085. The caller-cleanup shim uses ld de,sp+n / ld hl,(de)
; while DE is dead. LDSI is unsigned, so the mix frame opens
; with ld hl,-4 / add hl,sp. Mix is xor and xtime. rl de and
; sra hl are not that step. DE walks the round keys.

    SECTION code_clib

    PUBLIC  asm_aes_mixcol
    EXTERN  asm_aes_xtime

asm_aes_mixcol:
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
