;
; CRC-16/CCITT-FALSE. Polynomial 0x1021, non-reflected. Size core:
; one add hl,hl step under an 8-trip djnz, not eight pasted steps.
;
; Copyright (c) November 2026 Phillip Stevens (feilipu), MIT.
;
; Z80 family. z180, z80n, ez80, rabbit, kc160, and ixiy assemble this
; file. ixiy passes -IXIY, and the source still writes IX.
; State stays in HL (H is bits 15-8). IX is the source. BC is the
; count. add hl,hl and djnz are the step. asm returns the new CRC
; in HL and does not apply init.
; crc16_ccitt() starts at 0xFFFF. xorout is 0.
;
; smallc stack, low address first: ret, n, buf, crc.
; sdccdecl stack: ret, crc, buf, n.

    SECTION code_clib

    PUBLIC  crc16_ccitt_update
    PUBLIC  _crc16_ccitt_update
    PUBLIC  crc16_ccitt_update_callee
    PUBLIC  _crc16_ccitt_update_callee
    PUBLIC  crc16_ccitt_update_sdcc
    PUBLIC  _crc16_ccitt_update_sdcc
    PUBLIC  crc16_ccitt
    PUBLIC  _crc16_ccitt
    PUBLIC  crc16_ccitt_callee
    PUBLIC  _crc16_ccitt_callee
    PUBLIC  crc16_ccitt_sdcc
    PUBLIC  _crc16_ccitt_sdcc
    PUBLIC  asm_crc16_ccitt_update

    ; IX is callee-saved. The core uses it as the source, so every
    ; entry leaves the caller's IX above the return address. asm pops
    ; it before ret.

crc16_ccitt_update:
_crc16_ccitt_update:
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
    jp      asm_crc16_ccitt_update

crc16_ccitt_update_sdcc:
_crc16_ccitt_update_sdcc:
    pop     de
    push    ix
    push    de
    pop     hl
    ex      (sp), hl
    push    hl
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl+)
    push    de
    ld      e, (hl+)
    ld      d, (hl+)
    push    de
    pop     ix
    ld      c, (hl+)
    ld      b, (hl)
    pop     hl
    jp      asm_crc16_ccitt_update

    ; smallc callee. Consume n, buf and the CRC. After the two parks
    ; the keep is crc, n, caller IX, return (8 bytes) and the argument
    ; block above it is 6 bytes. Copy the keep onto that block, drop
    ; 6, and pop the parked crc and count.
crc16_ccitt_update_callee:
_crc16_ccitt_update_callee:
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
    jp      asm_crc16_ccitt_update

asm_crc16_ccitt_update:
crc16_loop:
    ld      a, b
    or      c
    jr      z, crc16_leave
    ld      a, (ix+0)
    inc     ix
    xor     h
    ld      h, a
    push    bc
    ld      b, 8
crc16_bit:
    add     hl, hl
    jr      nc, crc16_nox
    ld      a, h
    xor     0x10
    ld      h, a
    ld      a, l
    xor     0x21
    ld      l, a
crc16_nox:
    djnz    crc16_bit
    pop     bc
    dec     bc
    jr      crc16_loop

crc16_leave:
    pop     ix
    ret

    ; The frame's return address is crc16_finish. The update callee
    ; restores IX and returns there, and finish returns to the caller.
crc16_ccitt:
_crc16_ccitt:
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl+)
    ld      e, (hl+)
    ld      d, (hl)
    jr      crc16_frame

crc16_ccitt_sdcc:
_crc16_ccitt_sdcc:
    ld      hl, sp+2
    ld      e, (hl+)
    ld      d, (hl+)
    ld      c, (hl+)
    ld      b, (hl)

crc16_frame:
    ld      hl, 0xFFFF
    push    hl
    push    de
    push    bc
    ld      hl, crc16_finish
    push    hl
    jp      crc16_ccitt_update_callee

crc16_ccitt_callee:
_crc16_ccitt_callee:
    pop     hl
    pop     bc
    pop     de
    push    hl
    ld      hl, 0xFFFF
    push    hl
    push    de
    push    bc
    ld      hl, crc16_finish
    push    hl
    jp      crc16_ccitt_update_callee

crc16_finish:
    ret

IF __CLASSIC
    PUBLIC  ___crc16_ccitt_update
    PUBLIC  ___crc16_ccitt
    PUBLIC  ___crc16_ccitt_update_sdcc
    PUBLIC  ___crc16_ccitt_sdcc
    defc    ___crc16_ccitt_update = crc16_ccitt_update
    defc    ___crc16_ccitt = crc16_ccitt
    defc    ___crc16_ccitt_update_sdcc = crc16_ccitt_update_sdcc
    defc    ___crc16_ccitt_sdcc = crc16_ccitt_sdcc
ENDIF
