; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; CRC-8, polynomial 0x07, non-reflected. Size core: one add a,a step
; under an 8-trip djnz. Init of crc8() is 0xFF. xorout is 0.
;
;
; Z80 family. z180, z80n, ez80, rabbit, kc160, and ixiy assemble this
; file. ixiy passes -IXIY, and the source still writes IX.
; The running CRC stays in L. IX is the source. BC is the count.
; H is cleared on entry, so a promoted smallc word's high byte is
; ignored and the return is a clean uint8 in L.
;

    SECTION code_clib

    PUBLIC  asm_crc8_update

asm_crc8_update:
    ld      h, 0
crc8_loop:
    ld      a, b
    or      c
    jr      z, crc8_leave
    ld      a, (ix+0)
    inc     ix
    xor     l
    push    bc
    ld      b, 8
crc8_bit:
    add     a, a
    jr      nc, crc8_nox
    xor     0x07
crc8_nox:
    djnz    crc8_bit
    ld      l, a
    pop     bc
    dec     bc
    jr      crc8_loop

crc8_leave:
    pop     ix
    ret
