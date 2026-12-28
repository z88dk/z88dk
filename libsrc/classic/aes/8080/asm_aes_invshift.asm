; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; InvShiftRows. Undoes ShiftRows. HL comes back.
;
; 8080. ld hl,sp+n is ld hl,nn / add hl,sp and writes C.
; djnz is dec b / jp nz. (hl+) and (hl-) are the byte plus
; the increment. DE walks the round keys.

    SECTION code_clib

    PUBLIC  asm_aes_invshift

asm_aes_invshift:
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
