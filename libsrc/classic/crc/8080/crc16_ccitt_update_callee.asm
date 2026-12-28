; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc16_ccitt_update_callee
    PUBLIC  crc16_ccitt_update_callee
    PUBLIC  _crc16_ccitt_update_callee
    EXTERN  asm_crc16_ccitt_update

    ; smallc callee. Pop the three words. ex (sp),hl swaps the CRC
    ; with the return, which is already back on the stack.
crc16_ccitt_update_callee:
_crc16_ccitt_update_callee:
asm_crc16_ccitt_update_callee:
    pop     hl
    pop     bc
    pop     de
    ex      (sp), hl
    jp      asm_crc16_ccitt_update

IF __CLASSIC
    PUBLIC  ___crc16_ccitt_update_callee
    defc    ___crc16_ccitt_update_callee = crc16_ccitt_update_callee
ENDIF
