; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc32_smallc
    PUBLIC  crc32
    PUBLIC  _crc32
    EXTERN  asm_crc32_update_callee

    ; crc32() builds an update frame (init 0xFFFFFFFF) and complements
    ; the result. The frame's return address is crc32_finish, so the
    ; update callee returns there and the caller's stack is whatever
    ; the entry left under the frame.
crc32:
_crc32:
asm_crc32_smallc:
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl+)
    ld      e, (hl+)
    ld      d, (hl)
    jr      crc32_frame

crc32_frame:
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
    PUBLIC  ___crc32
    defc    ___crc32 = crc32
ENDIF
