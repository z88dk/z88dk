; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; One column at HL. Returns HL = HL+4.
; Stack: a0, a1, a2, a3, t, pad. t = a0^a1^a2^a3.
; p0 = a0 ^ t ^ xtime(a0^a1), and the same cycle. p3 uses a3^a0.
;
; 8080. ld hl,sp+n is ld hl,nn / add hl,sp and writes C.
; djnz is dec b / jp nz. (hl+) and (de+) are the byte plus
; the increment. DE walks the round keys.

    SECTION code_clib

    PUBLIC  asm_aes_mixcol
    EXTERN  asm_aes_xtime

asm_aes_mixcol:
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
