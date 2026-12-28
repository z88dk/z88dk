; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc8_callee
    PUBLIC  crc8_callee
    PUBLIC  _crc8_callee
    EXTERN  asm_crc8_update_callee

crc8_callee:
_crc8_callee:
asm_crc8_callee:
    pop     hl
    pop     bc
    pop     de
    push    hl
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
    PUBLIC  ___crc8_callee
    defc    ___crc8_callee = crc8_callee
ENDIF
