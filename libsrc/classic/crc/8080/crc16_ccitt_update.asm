; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc16_ccitt_update_smallc
    PUBLIC  crc16_ccitt_update
    PUBLIC  _crc16_ccitt_update
    EXTERN  asm_crc16_ccitt_update

    ; smallc caller-cleanup. Stack: ret, n, buf, crc.
crc16_ccitt_update:
_crc16_ccitt_update:
asm_crc16_ccitt_update_smallc:
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    push    bc
    ld      hl, sp+6
    ld      e, (hl+)
    ld      d, (hl)
    push    de
    ld      hl, sp+10
    ld      c, (hl+)
    ld      b, (hl)
    pop     de
    ld      hl, bc
    pop     bc
    jp      asm_crc16_ccitt_update

IF __CLASSIC
    PUBLIC  ___crc16_ccitt_update
    defc    ___crc16_ccitt_update = crc16_ccitt_update
ENDIF
