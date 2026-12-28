; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc16_ccitt_update_callee
    PUBLIC  crc16_ccitt_update_callee
    PUBLIC  _crc16_ccitt_update_callee
    EXTERN  asm_crc16_ccitt_update

    ; smallc callee. Consume n, buf and the CRC. After the two parks
    ; the keep is crc, n, caller IX, return (8 bytes) and the argument
    ; block above it is 6 bytes. Copy the keep onto that block, drop
    ; 6, and pop the parked crc and count.
crc16_ccitt_update_callee:
_crc16_ccitt_update_callee:
asm_crc16_ccitt_update_callee:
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
    jp      asm_crc16_ccitt_update

IF __CLASSIC
    PUBLIC  ___crc16_ccitt_update_callee
    defc    ___crc16_ccitt_update_callee = crc16_ccitt_update_callee
ENDIF
