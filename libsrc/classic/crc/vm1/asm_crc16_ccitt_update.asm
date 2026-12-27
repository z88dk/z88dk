; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; VM1 CRC-16/CCITT-FALSE. The 8080 register plan: state in HL, source
; in DE, count in BC. ld hl,sp+n is ld hl,nn / add hl,sp, not the RS
; prefix. ld a,(de+) is ld a,(de) / inc de. djnz is dec b / jp nz.
; No pop af: F bit 3 is the data-bank flag.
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
