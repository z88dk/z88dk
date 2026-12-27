; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc8_update_smallc
    PUBLIC  crc8_update
    PUBLIC  _crc8_update
    EXTERN  asm_crc8_update

    ; smallc caller-cleanup. Stack: ret, n, buf, crc word.
crc8_update:
_crc8_update:
asm_crc8_update_smallc:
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
    jp      asm_crc8_update

IF __CLASSIC
    PUBLIC  ___crc8_update
    defc    ___crc8_update = crc8_update
ENDIF
