;
; CRC-8, polynomial 0x07, non-reflected. Size core: one add a,a step
; under an 8-trip djnz. Init of crc8() is 0xFF. xorout is 0.
;
; Copyright (c) November 2026 Phillip Stevens (feilipu), MIT.
;
; Z80 family. z180, z80n, ez80, rabbit, kc160, and ixiy assemble this
; file. ixiy passes -IXIY, and the source still writes IX.
; The running CRC stays in L. IX is the source. BC is the count.
; H is cleared on entry, so a promoted smallc word's high byte is
; ignored and the return is a clean uint8 in L.
;
; smallc stack, low address first: ret, n, buf, crc word.
; sdccdecl stack: ret, crc byte, buf, n. The byte makes buf odd.

    SECTION code_clib

    PUBLIC  crc8_update
    PUBLIC  _crc8_update
    PUBLIC  crc8_update_callee
    PUBLIC  _crc8_update_callee
    PUBLIC  crc8_update_sdcc
    PUBLIC  _crc8_update_sdcc
    PUBLIC  crc8
    PUBLIC  _crc8
    PUBLIC  crc8_callee
    PUBLIC  _crc8_callee
    PUBLIC  crc8_sdcc
    PUBLIC  _crc8_sdcc
    PUBLIC  asm_crc8_update

    ; IX is callee-saved. The core uses it as the source, so every
    ; entry leaves the caller's IX above the return address. asm pops
    ; it before ret.

crc8_update:
_crc8_update:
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
    ld      d, (hl)
    ex      de, hl
    jp      asm_crc8_update

crc8_update_sdcc:
_crc8_update_sdcc:
    pop     de
    push    ix
    push    de
    pop     hl
    ex      (sp), hl
    push    hl
    ld      hl, sp+4
    ld      a, (hl+)
    ld      e, (hl+)
    ld      d, (hl+)
    push    de
    pop     ix
    ld      e, (hl+)
    ld      d, (hl)
    ld      l, a
    ld      b, d
    ld      c, e
    jp      asm_crc8_update

    ; smallc callee. Same 8-byte keep and 6-byte argument block as
    ; CRC-16. The parked word's low byte is the CRC.
crc8_update_callee:
_crc8_update_callee:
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
    ld      d, (hl)
    push    bc
    push    de
    ld      hl, sp+13
    ld      de, hl
    ld      hl, sp+7
    ld      bc, 8
    lddr
    ld      hl, 6
    add     hl, sp
    ld      sp, hl
    pop     de
    pop     bc
    ex      de, hl
    jp      asm_crc8_update

asm_crc8_update:
    ld      h, 0
crc8_loop:
    ld      a, b
    or      c
    jr      z, crc8_leave
    ld      a, (ix+0)
    inc     ix
    xor     l
    push    bc
    ld      b, 8
crc8_bit:
    add     a, a
    jr      nc, crc8_nox
    xor     0x07
crc8_nox:
    djnz    crc8_bit
    ld      l, a
    pop     bc
    dec     bc
    jr      crc8_loop

crc8_leave:
    pop     ix
    ret

crc8:
_crc8:
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl+)
    ld      e, (hl+)
    ld      d, (hl)
    jr      crc8_frame

crc8_sdcc:
_crc8_sdcc:
    ld      hl, sp+2
    ld      e, (hl+)
    ld      d, (hl+)
    ld      c, (hl+)
    ld      b, (hl)

crc8_frame:
    ld      hl, 0x00FF
    push    hl
    push    de
    push    bc
    ld      hl, crc8_finish
    push    hl
    jp      crc8_update_callee

crc8_callee:
_crc8_callee:
    pop     hl
    pop     bc
    pop     de
    push    hl
    ld      hl, 0x00FF
    push    hl
    push    de
    push    bc
    ld      hl, crc8_finish
    push    hl
    jp      crc8_update_callee

crc8_finish:
    ret

IF __CLASSIC
    PUBLIC  ___crc8_update
    PUBLIC  ___crc8
    PUBLIC  ___crc8_update_sdcc
    PUBLIC  ___crc8_sdcc
    defc    ___crc8_update = crc8_update
    defc    ___crc8 = crc8
    defc    ___crc8_update_sdcc = crc8_update_sdcc
    defc    ___crc8_sdcc = crc8_sdcc
ENDIF
