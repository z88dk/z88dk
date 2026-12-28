; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; 8080 CRC-16/CCITT-FALSE. State in HL, source in DE, count in BC.
; The shift is add hl,hl. The source byte is ld a,(de+), which is
; ld a,(de) / inc de. Pair copies are ld hl,bc. Stack addresses are
; ld hl,sp+n (ld hl,nn / add hl,sp). djnz is dec b / jp nz.
;
;
; asm entry: HL = crc, DE = source, BC = count, and only the return
; is on the stack. Returns HL.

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
