; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; 8080 CRC-32 size core. State is BC:DE so HL can stay the source
; (B is bits 31-24, E is bits 7-0). The count sits in the stack slot
; under the return address and is swapped with HL, the same shape as
; the optshape size reference. No index registers. The shift is
; or a / rra, not a 16-bit rotate.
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
