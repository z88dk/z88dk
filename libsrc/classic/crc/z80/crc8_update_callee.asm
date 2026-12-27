; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc8_update_callee
    PUBLIC  crc8_update_callee
    PUBLIC  _crc8_update_callee
    EXTERN  asm_crc8_update

    ; smallc callee. Same 8-byte keep and 6-byte argument block as
    ; CRC-16. The parked word's low byte is the CRC.
crc8_update_callee:
_crc8_update_callee:
asm_crc8_update_callee:
    pop     de
    push    ix
    push    de
    pop     hl
    ex      (sp), hl
    push    hl
    ld      hl, sp+4
    ld      c, (hl+)
    ld      b, (hl+)
    ld      e, (hl+)
    ld      d, (hl+)
    push    de
    pop     ix
    ld      e, (hl+)
    ld      d, (hl)
    push    bc
    push    de
    ld      hl, sp+13
    ld      de, hl
    ld      hl, sp+7
    ld      bc, 8
    lddr
    ld      hl, 6
    add     hl, sp
    ld      sp, hl
    pop     de
    pop     bc
    ex      de, hl
    jp      asm_crc8_update

IF __CLASSIC
    PUBLIC  ___crc8_update_callee
    defc    ___crc8_update_callee = crc8_update_callee
ENDIF
