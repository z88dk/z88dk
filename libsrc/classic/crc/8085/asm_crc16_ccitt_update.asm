; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; 8085 CRC-16/CCITT-FALSE. State in HL, source in DE, count in BC.
;
;
; Where DE is dead, a stack address is ld de,sp+n / ex de,hl (LDSI).
; ld hl,sp+n is only used while DE is live. The source byte is
; ld a,(de+). The bit trip is djnz, which is dec b / jp nz.
; rl de rotates DE left through carry at the same 10 cycles as
; add hl,hl, and it needs a clear carry-in. The state stays in HL,
; so the step is add hl,hl. sra hl shifts the other way and copies
; the sign.

    SECTION code_clib

    PUBLIC  asm_crc16_ccitt_update

asm_crc16_ccitt_update:
crc16_loop:
    ld      a, b
    or      c
    jp      z, crc16_leave

    ld      a, (de+)
    xor     h
    ld      h, a
    push    bc
    ld      b, 8
crc16_bit:
    add     hl, hl
    jp      nc, crc16_nox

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
    jp      crc16_loop

crc16_leave:
    ret
