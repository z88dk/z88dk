; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc8_smallc
    PUBLIC  crc8
    PUBLIC  _crc8
    EXTERN  asm_crc8_update_callee

crc8:
_crc8:
asm_crc8_smallc:
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl+)
    ld      e, (hl+)
    ld      d, (hl)
    jr      crc8_frame

crc8_frame:
    ld      hl, 0x00FF
    push    hl
    push    de
    push    bc
    ld      hl, crc8_finish
    push    hl
    jp      asm_crc8_update_callee

crc8_finish:
    ret

IF __CLASSIC
    PUBLIC  ___crc8
    defc    ___crc8 = crc8
ENDIF
