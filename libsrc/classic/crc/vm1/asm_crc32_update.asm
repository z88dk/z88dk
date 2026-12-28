; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; VM1 CRC-32 size core. The 8080 register plan: BC:DE state, HL
; source, stack count. Not the 8085 ld de,sp+n form (that byte is
; the RS prefix here). Discarded stack words use inc sp, never pop af,
; because F bit 3 is the data-bank flag.
;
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
    ex      de, hl
    ld      de, bc
    ret
