; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; Reflected CRC-32, polynomial 0xEDB88320. Size core: one right-shift
; step under an 8-trip djnz, not the unrolled speed sequence.
;
;
; Z80 family. z180, z80n, ez80, rabbit, kc160, and ixiy assemble this
; file. ixiy passes -IXIY, and the source still writes IX.
; State stays in DEHL (D is bits 31-24, L is bits 7-0). IX is the
; source. BC is the count. srl/rr and djnz are native on Z80.
; asm_crc32_update returns the new CRC in DEHL and does not apply
; init or the final XOR.
;
; smallc stack, low address first: ret, n, buf, crc low, crc high.
; sdccdecl stack: ret, crc low, crc high, buf, n.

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

    ; IX is callee-saved. The core uses it as the source, so every
    ; entry leaves the caller's IX above the return address. asm pops
    ; it before ret. pop af is not used: on Z80 it would keep a return
    ; address, and the same bytes are a bank trap on the other CPUs.
    ;
    ; Caller-cleanup smallc. Stack on entry: ret, n, buf, crc.
asm_crc32_update_smallc:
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
    jp      asm_crc32_update

    ; sdccdecl. Stack on entry: ret, crc, buf, n.
asm_crc32_update_sdcc:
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
    ld      c, (hl+)
    ld      b, (hl+)
    push    bc
    pop     ix
    ld      c, (hl+)
    ld      b, (hl)
    pop     hl
    jp      asm_crc32_update

    ; SDCC callee. The caller-cleanup load leaves saved IX, the return,
    ; and eight argument bytes. Slide the four-byte keep up by eight
    ; and drop the arguments. ldir copies that keep forward. The smallc callee uses lddr.
    ; Same classic object as the smallc callee. No separate list.
asm_crc32_update_sdcc_callee:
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
    ld      c, (hl+)
    ld      b, (hl+)
    push    bc
    pop     ix
    ld      c, (hl+)
    ld      b, (hl)
    pop     hl
    push    hl
    push    de
    push    bc
    ld      hl, sp+14
    ld      de, hl
    ld      hl, sp+6
    ld      bc, 4
    ldir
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

    ; smallc callee. Consume n, buf and the CRC. lddr slides the saved
    ; IX and the return over those words.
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

asm_crc32_update:
crc32_loop:
    ld      a, b
    or      c
    jr      z, crc32_leave
    ld      a, (ix+0)
    inc     ix
    xor     l
    ld      l, a
    push    bc
    ld      b, 8
crc32_bit:
    srl     d
    rr      e
    rr      h
    rr      l
    jr      nc, crc32_nox
    ld      a, l
    xor     0x20
    ld      l, a
    ld      a, h
    xor     0x83
    ld      h, a
    ld      a, e
    xor     0xB8
    ld      e, a
    ld      a, d
    xor     0xED
    ld      d, a
crc32_nox:
    djnz    crc32_bit
    pop     bc
    dec     bc
    jr      crc32_loop

crc32_leave:
    pop     ix
    ret

    ; crc32() builds an update frame (init 0xFFFFFFFF) and complements
    ; the result. The frame's return address is crc32_finish, so the
    ; update callee returns there and the caller's stack is whatever
    ; the entry left under the frame.
asm_crc32_smallc:
    ld      hl, sp+2
    ld      c, (hl+)
    ld      b, (hl+)
    ld      e, (hl+)
    ld      d, (hl)
    jr      crc32_frame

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
