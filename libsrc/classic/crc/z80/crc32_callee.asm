; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc32_callee
    PUBLIC  crc32_callee
    PUBLIC  _crc32_callee
    EXTERN  asm_crc32_update_callee

crc32_callee:
_crc32_callee:
asm_crc32_callee:
    pop     hl
    pop     bc
    pop     de
    push    hl
    ld      hl, 0xFFFF
    push    hl
    push    hl
    push    de
    push    bc
    ld      hl, crc32_finish
    push    hl
    jp      asm_crc32_update_callee

crc32_finish:
    ld      a, l
    cpl
    ld      l, a
    ld      a, h
    cpl
    ld      h, a
    ld      a, e
    cpl
    ld      e, a
    ld      a, d
    cpl
    ld      d, a
    ret

IF __CLASSIC
    PUBLIC  ___crc32_callee
    defc    ___crc32_callee = crc32_callee
ENDIF
