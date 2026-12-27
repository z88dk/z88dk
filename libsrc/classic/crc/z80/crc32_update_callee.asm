; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc callee preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc32_update_callee
    PUBLIC  crc32_update_callee
    PUBLIC  _crc32_update_callee
    EXTERN  asm_crc32_update

    ; smallc callee. Consume n, buf and the CRC. lddr slides the saved
    ; IX and the return over those words.
crc32_update_callee:
_crc32_update_callee:
asm_crc32_update_callee:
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
    ld      d, (hl+)
    push    de
    ld      e, (hl+)
    ld      d, (hl)
    pop     hl
    push    hl
    push    de
    push    bc
    ld      hl, sp+17
    ld      de, hl
    ld      hl, sp+9
    ld      bc, 10
    lddr
    ld      hl, 8
    add     hl, sp
    ld      sp, hl
    pop     bc
    pop     de
    pop     hl
    jp      asm_crc32_update

IF __CLASSIC
    PUBLIC  ___crc32_update_callee
    defc    ___crc32_update_callee = crc32_update_callee
ENDIF
