; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; 8080 CRC-8. State in L, source in DE, count in BC. The shift is
; add a,a. ld a,(de+) is ld a,(de) / inc de. djnz is dec b / jp nz.
; H is cleared on entry.
;
;

    SECTION code_clib

    PUBLIC  asm_crc8_update

asm_crc8_update:
    ld      h, 0
crc8_loop:
    ld      a, b
    or      c
    jp      z, crc8_leave
    ld      a, (de+)
    xor     l
    push    bc
    ld      b, 8
crc8_bit:
    add     a, a
    jp      nc, crc8_nox
    xor     0x07
crc8_nox:
    djnz    crc8_bit
    ld      l, a
    pop     bc
    dec     bc
    jp      crc8_loop

crc8_leave:
    ret
