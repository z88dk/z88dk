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
    ld      hl, sp+6
    call    crc32_load_state
    ; BC:DE is the CRC. Park it and copy n,ret over the CRC words
    ; with (hl+) / (de+), which are ld (hl) / inc hl and ld (de),a / inc de.
    push    de
    push    bc
    ld      hl, sp+10
    ld      de, hl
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
