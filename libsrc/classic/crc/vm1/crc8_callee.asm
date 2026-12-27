; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc8_callee
    PUBLIC  crc8_callee
    PUBLIC  _crc8_callee
    EXTERN  asm_crc8_update

crc8_callee:
_crc8_callee:
asm_crc8_callee:
    pop     hl
    pop     bc
    pop     de
    push    hl
    ld      hl, 0x00FF
    jp      asm_crc8_update

IF __CLASSIC
    PUBLIC  ___crc8_callee
    defc    ___crc8_callee = crc8_callee
ENDIF
