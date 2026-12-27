;
; 8085 CRC-16/CCITT-FALSE. State in HL, source in DE, count in BC.
;
; Copyright (c) November 2026 Phillip Stevens (feilipu), MIT.
;
; Where DE is dead, a stack address is ld de,sp+n / ex de,hl (LDSI).
; ld hl,sp+n is only used while DE is live. The source byte is
; ld a,(de+). The bit trip is djnz, which is dec b / jp nz.
; rl de rotates DE left through carry at the same 10 cycles as
; add hl,hl, and it needs a clear carry-in. The state stays in HL,
; so the step is add hl,hl. sra hl shifts the other way and copies
; the sign.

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

    ; smallc caller-cleanup. Stack: ret, n, buf, crc.
crc16_ccitt_update:
_crc16_ccitt_update:
    ld      de, sp+2
    ex      de, hl
    ld      c, (hl+)
    ld      b, (hl)
    push    bc
    ld      de, sp+6
    ex      de, hl
    ld      e, (hl+)
    ld      d, (hl)
    push    de
    ld      de, sp+10
    ex      de, hl
    ld      c, (hl+)
    ld      b, (hl)
    pop     de
    ld      hl, bc
    pop     bc
    jp      asm_crc16_ccitt_update

    ; sdccdecl caller-cleanup. Stack: ret, crc, buf, n.
crc16_ccitt_update_sdcc:
_crc16_ccitt_update_sdcc:
    ld      de, sp+6
    ex      de, hl
    ld      c, (hl+)
    ld      b, (hl)
    push    bc
    ld      de, sp+6
    ex      de, hl
    ld      e, (hl+)
    ld      d, (hl)
    push    de
    ld      de, sp+6
    ex      de, hl
    ld      c, (hl+)
    ld      b, (hl)
    pop     de
    ld      hl, bc
    pop     bc
    jp      asm_crc16_ccitt_update

crc16_ccitt_update_callee:
_crc16_ccitt_update_callee:
    pop     hl
    pop     bc
    pop     de
    ex      (sp), hl
    jp      asm_crc16_ccitt_update

asm_crc16_ccitt_update:
crc16_loop:
    ld      a, b
    or      c
    jp      z, crc16_leave

    ld      a, (de+)
    xor     h
    ld      h, a
    push    bc
    ld      b, 8
crc16_bit:
    add     hl, hl
    jp      nc, crc16_nox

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
    jp      crc16_loop

crc16_leave:
    ret

crc16_ccitt:
_crc16_ccitt:
    ld      de, sp+2
    ex      de, hl
    ld      c, (hl+)
    ld      b, (hl)
    ld      de, sp+4
    ex      de, hl
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, 0xFFFF
    jp      asm_crc16_ccitt_update

crc16_ccitt_sdcc:
_crc16_ccitt_sdcc:
    ld      de, sp+4
    ex      de, hl
    ld      c, (hl+)
    ld      b, (hl)
    ld      de, sp+2
    ex      de, hl
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, 0xFFFF
    jp      asm_crc16_ccitt_update

crc16_ccitt_callee:
_crc16_ccitt_callee:
    pop     hl
    pop     bc
    pop     de
    push    hl
    ld      hl, 0xFFFF
    jp      asm_crc16_ccitt_update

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
