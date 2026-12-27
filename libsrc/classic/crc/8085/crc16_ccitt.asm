; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; 8085 CRC-16/CCITT-FALSE. State in HL, source in DE, count in BC.
;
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
    PUBLIC  asm_crc16_ccitt_update_smallc
    PUBLIC  asm_crc16_ccitt_update_sdcc
    PUBLIC  asm_crc16_ccitt_update_callee
    PUBLIC  asm_crc16_ccitt_update_sdcc_callee
    defc    crc16_ccitt_update = asm_crc16_ccitt_update_smallc
    defc    _crc16_ccitt_update = asm_crc16_ccitt_update_sdcc
    defc    crc16_ccitt_update_callee = asm_crc16_ccitt_update_callee
    defc    _crc16_ccitt_update_callee = asm_crc16_ccitt_update_sdcc_callee

    PUBLIC  crc16_ccitt
    PUBLIC  _crc16_ccitt
    PUBLIC  crc16_ccitt_callee
    PUBLIC  _crc16_ccitt_callee
    PUBLIC  asm_crc16_ccitt_smallc
    PUBLIC  asm_crc16_ccitt_sdcc
    PUBLIC  asm_crc16_ccitt_callee
    PUBLIC  asm_crc16_ccitt_sdcc_callee
    defc    crc16_ccitt = asm_crc16_ccitt_smallc
    defc    _crc16_ccitt = asm_crc16_ccitt_sdcc
    defc    crc16_ccitt_callee = asm_crc16_ccitt_callee
    defc    _crc16_ccitt_callee = asm_crc16_ccitt_sdcc_callee

    PUBLIC  asm_crc16_ccitt_update

    ; smallc caller-cleanup. Stack: ret, n, buf, crc.
asm_crc16_ccitt_update_smallc:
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
asm_crc16_ccitt_update_sdcc:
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

    ; SDCC callee, right to left. Rebuild the smallc stack
    ; (ret, n, buf, crc) and join that callee.
    ; Same classic object as the smallc callee. No separate list.
asm_crc16_ccitt_update_sdcc_callee:
    pop     de
    pop     hl
    pop     bc
    ex      (sp), hl
    push    bc
    push    hl
    push    de
    jp      asm_crc16_ccitt_update_callee

asm_crc16_ccitt_update_callee:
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

asm_crc16_ccitt_smallc:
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

asm_crc16_ccitt_sdcc:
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

asm_crc16_ccitt_callee:
    pop     hl
    pop     bc
    pop     de
    push    hl
    ld      hl, 0xFFFF
    jp      asm_crc16_ccitt_update


    ; SDCC one-shot callee. Pop buf, then n, and build the
    ; same frame as the smallc callee.
asm_crc16_ccitt_sdcc_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, 0xFFFF
    jp      asm_crc16_ccitt_update


IF __CLASSIC
    PUBLIC  ___crc16_ccitt_update
    PUBLIC  ___crc16_ccitt
    defc    ___crc16_ccitt_update = crc16_ccitt_update
    defc    ___crc16_ccitt = crc16_ccitt
ENDIF
