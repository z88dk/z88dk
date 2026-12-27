; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc16_ccitt_update_smallc
    PUBLIC  crc16_ccitt_update
    PUBLIC  _crc16_ccitt_update
    EXTERN  asm_crc16_ccitt_update

    ; IX is callee-saved. The core uses it as the source, so every
    ; entry leaves the caller's IX above the return address. asm pops
    ; it before ret.
crc16_ccitt_update:
_crc16_ccitt_update:
asm_crc16_ccitt_update_smallc:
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
    ex      de, hl
    jp      asm_crc16_ccitt_update

IF __CLASSIC
    PUBLIC  ___crc16_ccitt_update
    defc    ___crc16_ccitt_update = crc16_ccitt_update
ENDIF
