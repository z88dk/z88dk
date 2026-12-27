; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc32_update_smallc
    PUBLIC  crc32_update
    PUBLIC  _crc32_update
    EXTERN  asm_crc32_update

    ; smallc caller-cleanup. Stack: ret, n, buf, crc low, crc high.
    ; Push a private count and leave the caller's arguments in place.
crc32_update:
_crc32_update:
asm_crc32_update_smallc:
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    push    bc
    ld      hl, sp+6
    ld      e, (hl+)
    ld      d, (hl)
    push    de
    ld      hl, sp+10
    call    crc32_load_state
    pop     hl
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
    PUBLIC  ___crc32_update
    defc    ___crc32_update = crc32_update
ENDIF
