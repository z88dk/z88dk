; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; InvShiftRows. Undoes ShiftRows. HL comes back.
;
; gbz80. ld hl,sp+n is native and forces Z to 0. (hl+) and
; (hl-) on A are native. djnz is dec b / jr nz. Pair copies
; are ld de,hl. DE walks the round keys. The core has no IX.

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
