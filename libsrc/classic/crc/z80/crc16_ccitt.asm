; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc16_ccitt_smallc
    PUBLIC  crc16_ccitt
    PUBLIC  _crc16_ccitt
    EXTERN  asm_crc16_ccitt_update_callee

    ; The frame's return address is crc16_finish. The update callee
    ; restores IX and returns there, and finish returns to the caller.
crc16_ccitt:
_crc16_ccitt:
asm_crc16_ccitt_smallc:
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl+)
    ld      e, (hl+)
    ld      d, (hl)
    jr      crc16_frame

crc16_frame:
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
    PUBLIC  ___crc16_ccitt
    defc    ___crc16_ccitt = crc16_ccitt
ENDIF
