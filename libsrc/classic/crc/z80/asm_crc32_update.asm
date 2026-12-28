; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; Reflected CRC-32, polynomial 0xEDB88320. Size core: one right-shift
; step under an 8-trip djnz, not the unrolled speed sequence.
;
;
; Z80 family. z180, z80n, ez80, rabbit, kc160, and ixiy assemble this
; file. ixiy passes -IXIY, and the source still writes IX.
; State stays in DEHL (D is bits 31-24, L is bits 7-0). IX is the
; source. BC is the count. srl/rr and djnz are native on Z80.
; asm_crc32_update returns the new CRC in DEHL and does not apply
; init or the final XOR.
;

    SECTION code_clib

    PUBLIC  asm_crc32_update

asm_crc32_update:
crc32_loop:
    ld      a, b
    or      c
    jr      z, crc32_leave
    ld      a, (ix+0)
    inc     ix
    xor     l
    ld      l, a
    push    bc
    ld      b, 8
crc32_bit:
    srl     d
    rr      e
    rr      h
    rr      l
    jr      nc, crc32_nox
    ld      a, l
    xor     0x20
    ld      l, a
    ld      a, h
    xor     0x83
    ld      h, a
    ld      a, e
    xor     0xB8
    ld      e, a
    ld      a, d
    xor     0xED
    ld      d, a
crc32_nox:
    djnz    crc32_bit
    pop     bc
    dec     bc
    jr      crc32_loop

crc32_leave:
    pop     ix
    ret
