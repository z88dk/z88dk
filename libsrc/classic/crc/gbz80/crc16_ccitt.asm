; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; gbz80 CRC-16/CCITT-FALSE. State in HL, source in DE, count in BC.
; ld hl,sp+n is the native F8 form. ld a,(de+) is ld a,(de) / inc de.
; djnz is dec b / jr nz. ex (sp),hl is not used. The callee swaps the
; buried CRC up with byte stores, then pops it.
;
;
; asm entry: HL = crc, DE = source, BC = count, and only the return
; is on the stack. Returns HL.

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
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    push    bc
    ld      hl, sp+6
    ld      e, (hl+)
    ld      d, (hl)
    push    de
    ld      hl, sp+10
    ld      c, (hl+)
    ld      b, (hl)
    pop     de
    ld      hl, bc
    pop     bc
    jp      asm_crc16_ccitt_update

    ; sdccdecl caller-cleanup. Stack: ret, crc, buf, n.
crc16_ccitt_update_sdcc:
_crc16_ccitt_update_sdcc:
    ld      hl, sp+6
    ld      c, (hl+)
    ld      b, (hl)
    push    bc
    ld      hl, sp+6
    ld      e, (hl+)
    ld      d, (hl)
    push    de
    ld      hl, sp+6
    ld      c, (hl+)
    ld      b, (hl)
    pop     de
    ld      hl, bc
    pop     bc
    jp      asm_crc16_ccitt_update

    ; smallc callee. Park n over the return, swap that return with
    ; the CRC word by bytes, then pop n and the CRC. ex (sp),hl is
    ; a helper on this CPU, so the swap is two byte exchanges.
crc16_ccitt_update_callee:
_crc16_ccitt_update_callee:
    pop     hl
    pop     bc
    pop     de
    push    hl
    push    bc
    ld      hl, sp+2
    ld      a, (hl)
    ld      hl, sp+4
    ld      b, (hl)
    ld      (hl), a
    ld      hl, sp+2
    ld      (hl), b
    ld      hl, sp+3
    ld      a, (hl)
    ld      hl, sp+5
    ld      b, (hl)
    ld      (hl), a
    ld      hl, sp+3
    ld      (hl), b
    pop     bc
    pop     hl
    jp      asm_crc16_ccitt_update

asm_crc16_ccitt_update:
crc16_loop:
    ld      a, b
    or      c
    jr      z, crc16_leave
    ld      a, (de+)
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
    ret

crc16_ccitt:
_crc16_ccitt:
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, 0xFFFF
    jp      asm_crc16_ccitt_update

crc16_ccitt_sdcc:
_crc16_ccitt_sdcc:
    ld      hl, sp+2
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, sp+4
    ld      c, (hl+)
    ld      b, (hl)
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
