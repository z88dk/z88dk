; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc8_smallc
    PUBLIC  crc8
    PUBLIC  _crc8
    EXTERN  asm_crc8_update

crc8:
_crc8:
asm_crc8_smallc:
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, 0x00FF
    jp      asm_crc8_update

IF __CLASSIC
    PUBLIC  ___crc8
    defc    ___crc8 = crc8
ENDIF
