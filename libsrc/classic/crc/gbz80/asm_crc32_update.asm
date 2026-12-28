; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; gbz80 CRC-32 size core. State is BC:DE (B is bits 31-24, E is
; bits 7-0) and the source stays in HL. The count is a stack slot.
; ex (sp),hl is not used. The shift is srl/rr, one step under an
; 8-trip counter, matching the optshape size reference.
;
;
; Entry stack for the loop: count, return. HL = source. BC:DE = crc.
; Returns DEHL.

    SECTION code_clib

    PUBLIC  asm_crc32_update

asm_crc32_update:
    push    hl
    ld      hl, sp+2
    ld      a, (hl+)
    or      (hl)
    pop     hl
    jp      z, crc32_store
crc32_loop:
    ld      a, (hl+)
    xor     e
    ld      e, a
    ld      a, 8
crc32_bit:
    push    af
    srl     b
    rr      c
    rr      d
    rr      e
    jr      nc, crc32_nox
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
    jr      nz, crc32_bit
    push    hl
    ld      hl, sp+2
    ld      a, (hl)
    sub     1
    ld      (hl+), a
    ld      a, (hl)
    sbc     a, 0
    ld      (hl), a
    dec     hl
    or      (hl)
    pop     hl
    jp      nz, crc32_loop

crc32_store:
    pop     hl
    ld      hl, de          ; gbz80 has no ex de,hl
    ld      de, bc
    ret
