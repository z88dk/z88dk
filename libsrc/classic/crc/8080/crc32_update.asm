; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; 8080 CRC-32 size core. State is BC:DE so HL can stay the source
; (B is bits 31-24, E is bits 7-0). The count sits in the stack slot
; under the return address and is swapped with HL, the same shape as
; the optshape size reference. No index registers. The shift is
; or a / rra, not a 16-bit rotate.
;
;
; Entry stack for the loop: count, return. HL = source. BC:DE = crc.
; Returns DEHL.

    SECTION code_clib

    PUBLIC  crc32_update
    PUBLIC  _crc32_update
    PUBLIC  crc32_update_callee
    PUBLIC  _crc32_update_callee
    PUBLIC  asm_crc32_update_smallc
    PUBLIC  asm_crc32_update_sdcc
    PUBLIC  asm_crc32_update_callee
    PUBLIC  asm_crc32_update_sdcc_callee
    defc    crc32_update = asm_crc32_update_smallc
    defc    _crc32_update = asm_crc32_update_sdcc
    defc    crc32_update_callee = asm_crc32_update_callee
    defc    _crc32_update_callee = asm_crc32_update_sdcc_callee

    PUBLIC  crc32
    PUBLIC  _crc32
    PUBLIC  crc32_callee
    PUBLIC  _crc32_callee
    PUBLIC  asm_crc32_smallc
    PUBLIC  asm_crc32_sdcc
    PUBLIC  asm_crc32_callee
    PUBLIC  asm_crc32_sdcc_callee
    defc    crc32 = asm_crc32_smallc
    defc    _crc32 = asm_crc32_sdcc
    defc    crc32_callee = asm_crc32_callee
    defc    _crc32_callee = asm_crc32_sdcc_callee

    PUBLIC  asm_crc32_update

    ; smallc caller-cleanup. Stack: ret, n, buf, crc low, crc high.
    ; Push a private count and leave the caller's arguments in place.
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

    ; sdccdecl caller-cleanup. Stack: ret, crc low, crc high, buf, n.
asm_crc32_update_sdcc:
    ld      hl, sp+8
    ld      c, (hl+)
    ld      b, (hl)
    push    bc
    ld      hl, sp+8
    ld      e, (hl+)
    ld      d, (hl)
    push    de
    ld      hl, sp+6
    call    crc32_load_state
    pop     hl
    jp      asm_crc32_update

    ; SDCC callee. Stack on entry: ret, crc low, crc high, buf, n.
    ; One CRC word is four bytes. Leave count, return for the core,
    ; HL = buf, DE = crc low, BC = crc high.
    ; Same classic object as the smallc callee. No separate list.
asm_crc32_update_sdcc_callee:
    ld      hl, sp+8
    ld      c, (hl+)
    ld      b, (hl)
    push    bc
    ld      hl, sp+6
    ld      c, (hl+)
    ld      b, (hl)
    ld      hl, sp+4
    ld      e, (hl+)
    ld      d, (hl)
    ld      hl, sp+8
    ld      a, (hl+)
    ld      h, (hl)
    ld      l, a
    push    hl
    push    de
    push    bc
    ld      hl, sp+6
    ld      a, (hl)
    ld      hl, sp+14
    ld      (hl), a
    ld      hl, sp+7
    ld      a, (hl)
    ld      hl, sp+15
    ld      (hl), a
    ld      hl, sp+8
    ld      a, (hl)
    ld      hl, sp+16
    ld      (hl), a
    ld      hl, sp+9
    ld      a, (hl)
    ld      hl, sp+17
    ld      (hl), a
    pop     bc
    pop     de
    pop     hl
    inc     sp
    inc     sp
    inc     sp
    inc     sp
    inc     sp
    inc     sp
    inc     sp
    inc     sp
    jp      asm_crc32_update

    ; smallc callee. Consume the argument block. Stack on loop entry
    ; is count, return and nothing under it.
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

asm_crc32_update:
crc32_loop:
    ex      (sp), hl
    ld      a, h
    or      l
    jp      z, crc32_store
    dec     hl
    ex      (sp), hl
    ld      a, (hl+)
    xor     e
    ld      e, a
    ld      a, 8
crc32_bit:
    push    af
    ld      a, b
    or      a
    rra
    ld      b, a
    ld      a, c
    rra
    ld      c, a
    ld      a, d
    rra
    ld      d, a
    ld      a, e
    rra
    ld      e, a
    jp      nc, crc32_nox
    ld      a, e
    xor     0x20
    ld      e, a
    ld      a, d
    xor     0x83
    ld      d, a
    ld      a, c
    xor     0xB8
    ld      c, a
    ld      a, b
    xor     0xED
    ld      b, a
crc32_nox:
    pop     af
    dec     a
    jp      nz, crc32_bit
    jp      crc32_loop

crc32_store:
    pop     hl
    ld      hl, de
    ld      de, bc
    ret

asm_crc32_smallc:
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl+)
    ld      e, (hl+)
    ld      d, (hl)
    jp      crc32_frame

asm_crc32_sdcc:
    ld      hl, sp+2
    ld      e, (hl+)
    ld      d, (hl+)
    ld      c, (hl+)
    ld      b, (hl)

crc32_frame:
    ld      hl, 0xFFFF
    push    hl
    push    hl
    push    de
    push    bc
    ld      hl, crc32_finish
    push    hl
    jp      asm_crc32_update_callee

asm_crc32_callee:
    pop     hl
    pop     bc
    pop     de
    push    hl
    ld      hl, 0xFFFF
    push    hl
    push    hl
    push    de
    push    bc
    ld      hl, crc32_finish
    push    hl
    jp      asm_crc32_update_callee


    ; SDCC one-shot callee. Pop buf, then n, and build the
    ; same frame as the smallc callee.
asm_crc32_sdcc_callee:
    pop     hl
    pop     de
    pop     bc
    push    hl
    ld      hl, 0xFFFF
    push    hl
    push    hl
    push    de
    push    bc
    ld      hl, crc32_finish
    push    hl
    jp      asm_crc32_update_callee

crc32_finish:
    ld      a, l
    cpl
    ld      l, a
    ld      a, h
    cpl
    ld      h, a
    ld      a, e
    cpl
    ld      e, a
    ld      a, d
    cpl
    ld      d, a
    ret


IF __CLASSIC
    PUBLIC  ___crc32_update
    PUBLIC  ___crc32
    defc    ___crc32_update = crc32_update
    defc    ___crc32 = crc32
ENDIF
