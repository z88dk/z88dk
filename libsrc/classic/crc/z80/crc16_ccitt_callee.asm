; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc16_ccitt_callee
    PUBLIC  crc16_ccitt_callee
    PUBLIC  _crc16_ccitt_callee
    EXTERN  asm_crc16_ccitt_update_callee

crc16_ccitt_callee:
_crc16_ccitt_callee:
asm_crc16_ccitt_callee:
    pop     hl
    pop     bc
    pop     de
    push    hl
    ld      hl, 0xFFFF
    push    hl
    push    de
    push    bc
    ld      hl, crc16_finish
    push    hl
    jp      asm_crc16_ccitt_update_callee

crc16_finish:
    ret

IF __CLASSIC
    PUBLIC  ___crc16_ccitt_callee
    defc    ___crc16_ccitt_callee = crc16_ccitt_callee
ENDIF
