; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc16_ccitt_update_callee
    PUBLIC  crc16_ccitt_update_callee
    PUBLIC  _crc16_ccitt_update_callee
    EXTERN  asm_crc16_ccitt_update

    ; smallc callee. Park n over the return, swap that return with
    ; the CRC word by bytes, then pop n and the CRC. ex (sp),hl is
    ; a helper on this CPU, so the swap is two byte exchanges.
crc16_ccitt_update_callee:
_crc16_ccitt_update_callee:
asm_crc16_ccitt_update_callee:
    pop     hl
    pop     bc
    pop     de
    push    hl
    push    bc
    ld      hl, sp+2
    ld      a, (hl)
    ld      hl, sp+4
    ld      b, (hl)
    ld      (hl), a
    ld      hl, sp+2
    ld      (hl), b
    ld      hl, sp+3
    ld      a, (hl)
    ld      hl, sp+5
    ld      b, (hl)
    ld      (hl), a
    ld      hl, sp+3
    ld      (hl), b
    pop     bc
    pop     hl
    jp      asm_crc16_ccitt_update

IF __CLASSIC
    PUBLIC  ___crc16_ccitt_update_callee
    defc    ___crc16_ccitt_update_callee = crc16_ccitt_update_callee
ENDIF
