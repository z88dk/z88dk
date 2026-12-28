; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; 8085 CRC-8. State in L, source in DE, count in BC. H is cleared
; on entry.
;
;
; Where DE is dead, a stack address is ld de,sp+n / ex de,hl.
; ld a,(de+) walks the buffer. djnz is dec b / jp nz.
; The step is add a,a (4 cycles). rl de is a 16-bit left rotate
; (10 cycles). sra hl shifts right and copies the sign. The byte
; step uses neither.

    SECTION code_clib

    PUBLIC  asm_crc8_update

asm_crc8_update:
    ld      h, 0
crc8_loop:
    ld      a, b
    or      c
    jp      z, crc8_leave

    ld      a, (de+)
    xor     l
    push    bc
    ld      b, 8
crc8_bit:
    add     a, a
    jp      nc, crc8_nox

    xor     0x07
crc8_nox:
    djnz    crc8_bit
    ld      l, a
    pop     bc
    dec     bc
    jp      crc8_loop

crc8_leave:
    ret
