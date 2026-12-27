; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc16_ccitt_smallc
    PUBLIC  crc16_ccitt
    PUBLIC  _crc16_ccitt
    EXTERN  asm_crc16_ccitt_update

crc16_ccitt:
_crc16_ccitt:
asm_crc16_ccitt_smallc:
    ld      de, sp+2
    ex      de, hl
    ld      c, (hl+)
    ld      b, (hl)
    ld      de, sp+4
    ex      de, hl
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, 0xFFFF
    jp      asm_crc16_ccitt_update

IF __CLASSIC
    PUBLIC  ___crc16_ccitt
    defc    ___crc16_ccitt = crc16_ccitt
ENDIF
