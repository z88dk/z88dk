; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; CRC-16/CCITT-FALSE. Polynomial 0x1021, non-reflected. Size core:
; one add hl,hl step under an 8-trip djnz, not eight pasted steps.
;
;
; Z80 family. z180, z80n, ez80, rabbit, kc160, and ixiy assemble this
; file. ixiy passes -IXIY, and the source still writes IX.
; State stays in HL (H is bits 15-8). IX is the source. BC is the
; count. add hl,hl and djnz are the step. asm returns the new CRC
; in HL and does not apply init.
; crc16_ccitt() starts at 0xFFFF. xorout is 0.
;

    SECTION code_clib

    PUBLIC  asm_crc16_ccitt_update

asm_crc16_ccitt_update:
crc16_loop:
    ld      a, b
    or      c
    jr      z, crc16_leave
    ld      a, (ix+0)
    inc     ix
    xor     h
    ld      h, a
    push    bc
    ld      b, 8
crc16_bit:
    add     hl, hl
    jr      nc, crc16_nox
    ld      a, h
    xor     0x10
    ld      h, a
    ld      a, l
    xor     0x21
    ld      l, a
crc16_nox:
    djnz    crc16_bit
    pop     bc
    dec     bc
    jr      crc16_loop

crc16_leave:
    pop     ix
    ret
