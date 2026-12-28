; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; GF(2^8) for AES. Polynomial 0x11b, reduced as xtime: shift, and
; xor 0x1b when the high bit was set. No table.
;
; Preserves BC, DE, and HL. The core does not use IX.
;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. jr is native. The trip count sits in D.
; add a,a is the xtime shift. The core does not use IX.
; asm_aes_xtime keeps BC, DE, and HL.

    SECTION code_clib

    PUBLIC  asm_aes_xtime

asm_aes_xtime:
    add     a, a
    ret     nc

    xor     0x1b
    ret
