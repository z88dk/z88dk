; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; smallc caller-cleanup preamble. Classic SDCC uses this entry.

    SECTION code_clib

    PUBLIC  asm_crc32_update_smallc
    PUBLIC  crc32_update
    PUBLIC  _crc32_update
    EXTERN  asm_crc32_update

    ; IX is callee-saved. The core uses it as the source, so every
    ; entry leaves the caller's IX above the return address. asm pops
    ; it before ret. pop af is not used: on Z80 it would keep a return
    ; address, and the same bytes are a bank trap on the other CPUs.
    ;
    ; Caller-cleanup smallc. Stack on entry: ret, n, buf, crc.
crc32_update:
_crc32_update:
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

IF __CLASSIC
    PUBLIC  ___crc32_update
    defc    ___crc32_update = crc32_update
ENDIF
