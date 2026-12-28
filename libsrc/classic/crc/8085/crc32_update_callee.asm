; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc32_update_callee
    PUBLIC  crc32_update_callee
    PUBLIC  _crc32_update_callee
    EXTERN  asm_crc32_update

    ; smallc callee. Consume the argument block. Stack on loop entry
    ; is count, return and nothing under it.
crc32_update_callee:
_crc32_update_callee:
asm_crc32_update_callee:
    pop     hl
    pop     bc
    pop     de
    push    hl
    push    bc
    push    de
    ld      de, sp+6
    ex      de, hl
    call    crc32_load_state
    push    de
    push    bc
    ld      de, sp+10
    ld      hl, sp+6
    ld      a, (hl+)
    ld      (de+), a
    ld      a, (hl+)
    ld      (de+), a
    ld      a, (hl+)
    ld      (de+), a
    ld      a, (hl)
    ld      (de), a
    pop     bc
    pop     de
    pop     hl
    inc     sp
    inc     sp
    inc     sp
    inc     sp
    jp      asm_crc32_update

    ; HL points at the low byte of the CRC. BC:DE = state. HL is
    ; walked with inc, so the pointer must not be needed afterwards.
crc32_load_state:
    ld      e, (hl+)
    ld      d, (hl+)
    ld      c, (hl+)
    ld      b, (hl)
    ret

IF __CLASSIC
    PUBLIC  ___crc32_update_callee
    defc    ___crc32_update_callee = crc32_update_callee
ENDIF
