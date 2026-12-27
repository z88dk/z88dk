; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; gbz80 CRC-8. State in L, source in DE, count in BC. H is cleared
; on entry. ld hl,sp+n is the native F8 form. ld a,(de+) is
; ld a,(de) / inc de. djnz is dec b / jr nz. ex (sp),hl is not used.
;
;
; smallc passes the CRC as a word. sdccdecl passes one byte at SP+2,
; so the buffer sits at SP+3.

    SECTION code_clib

    PUBLIC  crc8_update
    PUBLIC  _crc8_update
    PUBLIC  crc8_update_callee
    PUBLIC  _crc8_update_callee
    PUBLIC  asm_crc8_update_smallc
    PUBLIC  asm_crc8_update_sdcc
    PUBLIC  asm_crc8_update_callee
    PUBLIC  asm_crc8_update_sdcc_callee
    defc    crc8_update = asm_crc8_update_smallc
    defc    _crc8_update = asm_crc8_update_sdcc
    defc    crc8_update_callee = asm_crc8_update_callee
    defc    _crc8_update_callee = asm_crc8_update_sdcc_callee

    PUBLIC  crc8
    PUBLIC  _crc8
    PUBLIC  crc8_callee
    PUBLIC  _crc8_callee
    PUBLIC  asm_crc8_smallc
    PUBLIC  asm_crc8_sdcc
    PUBLIC  asm_crc8_callee
    PUBLIC  asm_crc8_sdcc_callee
    defc    crc8 = asm_crc8_smallc
    defc    _crc8 = asm_crc8_sdcc
    defc    crc8_callee = asm_crc8_callee
    defc    _crc8_callee = asm_crc8_sdcc_callee

    PUBLIC  asm_crc8_update

    ; smallc caller-cleanup. Stack: ret, n, buf, crc word.
asm_crc8_update_smallc:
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
    jp      asm_crc8_update

    ; sdccdecl. Stack: ret, crc byte, buf, n.
asm_crc8_update_sdcc:
    ld      hl, sp+5
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+3
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, sp+2
    ld      l, (hl)
    jp      asm_crc8_update

    ; Same byte swap as CRC-16. The popped word's low byte is the CRC.
    ; SDCC callee. One CRC byte at SP+2, then buf, then n.
    ; The smallc callee reads a word and cannot be aliased here.
    ; Same classic object as the smallc callee. No separate list.
asm_crc8_update_sdcc_callee:
    ld      hl, sp+5
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+3
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, sp+2
    ld      l, (hl)
    push    hl
    push    de
    push    bc
    ld      hl, sp+6
    ld      a, (hl+)
    ld      c, a
    ld      a, (hl)
    ld      b, a
    ld      hl, sp+11
    ld      (hl), c
    inc     hl
    ld      (hl), b
    pop     bc
    pop     de
    pop     hl
    inc     sp
    inc     sp
    inc     sp
    inc     sp
    inc     sp
    jp      asm_crc8_update

asm_crc8_update_callee:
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
    jp      asm_crc8_update

asm_crc8_update:
    ld      h, 0
crc8_loop:
    ld      a, b
    or      c
    jr      z, crc8_leave
    ld      a, (de+)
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
    ret

asm_crc8_smallc:
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, 0x00FF
    jp      asm_crc8_update

asm_crc8_sdcc:
    ld      hl, sp+2
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, sp+4
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, 0x00FF
    jp      asm_crc8_update

asm_crc8_callee:
    pop     hl
    pop     bc
    pop     de
    push    hl
    ld      hl, 0x00FF
    jp      asm_crc8_update


    ; SDCC one-shot callee. Pop buf, then n, and build the
    ; same frame as the smallc callee.
asm_crc8_sdcc_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, 0x00FF
    jp      asm_crc8_update


IF __CLASSIC
    PUBLIC  ___crc8_update
    PUBLIC  ___crc8
    defc    ___crc8_update = crc8_update
    defc    ___crc8 = crc8
ENDIF
