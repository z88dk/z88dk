; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; 8085 CRC-32 size core. Same BC:DE state and stack count as the
; 8080 core. The source byte is ld a,(hl+), which is ld a,(hl) / inc hl.
;
;
; The reflected step is a logical right shift. rl de rotates DE left
; through carry (10 cycles). sra hl is an arithmetic shift that copies
; bit 15. The optshape 8085 size reference uses neither. The step is
; or a / rra through A.
;
; Where DE is dead, a stack address is ld de,sp+n / ex de,hl (LDSI).
; ld hl,sp+n is the longer ex / LDSI / ex form, used only while DE
; holds the CRC. (de+) is ld (de),a / inc de.
;
; Entry stack for the loop: count, return. HL = source. BC:DE = crc.
; Returns DEHL.

    SECTION code_clib

    PUBLIC  asm_crc32_update

asm_crc32_update:
crc32_loop:
    ex      (sp), hl
    ld      a, h
    or      l
    jp      z, crc32_store

    dec     hl
    ex      (sp), hl
    ld      a, (hl+)
    xor     e
    ld      e, a
    ld      a, 8
crc32_bit:
    push    af
    ld      a, b
    or      a
    rra
    ld      b, a
    ld      a, c
    rra
    ld      c, a
    ld      a, d
    rra
    ld      d, a
    ld      a, e
    rra
    ld      e, a
    jp      nc, crc32_nox

    ld      a, e
    xor     0x20
    ld      e, a
    ld      a, d
    xor     0x83
    ld      d, a
    ld      a, c
    xor     0xB8
    ld      c, a
    ld      a, b
    xor     0xED
    ld      b, a
crc32_nox:
    pop     af
    dec     a
    jp      nz, crc32_bit

    jp      crc32_loop

crc32_store:
    pop     hl
    ld      hl, de
    ld      de, bc
    ret
