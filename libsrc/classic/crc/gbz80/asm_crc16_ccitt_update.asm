; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; gbz80 CRC-16/CCITT-FALSE. State in HL, source in DE, count in BC.
; ld hl,sp+n is the native F8 form. ld a,(de+) is ld a,(de) / inc de.
; djnz is dec b / jr nz. ex (sp),hl is not used. The callee swaps the
; buried CRC up with byte stores, then pops it.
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
    jr      z, crc16_leave
    ld      a, (de+)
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
    ret
