; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; GF(2^8) for AES. Polynomial 0x11b, reduced as xtime: shift, and
; xor 0x1b when the high bit was set. No table.
;
; Preserves BC, DE, and HL. The core does not use IX.
;
; 8085. jr assembles as jp. add a,a is the xtime shift.
; rl de rotates DE left through carry. sra hl is an
; arithmetic shift of HL. The byte step uses neither.
; asm_aes_xtime keeps BC, DE, and HL.

    SECTION code_clib

    PUBLIC  asm_aes_xtime

asm_aes_xtime:
    add     a, a
    ret     nc

    xor     0x1b
    ret
