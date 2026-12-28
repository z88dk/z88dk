; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; gbz80 CRC-8. State in L, source in DE, count in BC. H is cleared
; on entry. ld hl,sp+n is the native F8 form. ld a,(de+) is
; ld a,(de) / inc de. djnz is dec b / jr nz. ex (sp),hl is not used.
;
;

    SECTION code_clib

    PUBLIC  asm_crc8_update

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
