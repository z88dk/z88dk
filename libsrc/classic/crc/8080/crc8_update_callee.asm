; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc8_update_callee
    PUBLIC  crc8_update_callee
    PUBLIC  _crc8_update_callee
    EXTERN  asm_crc8_update

crc8_update_callee:
_crc8_update_callee:
asm_crc8_update_callee:
    pop     hl
    pop     bc
    pop     de
    ex      (sp), hl
    jp      asm_crc8_update

IF __CLASSIC
    PUBLIC  ___crc8_update_callee
    defc    ___crc8_update_callee = crc8_update_callee
ENDIF
