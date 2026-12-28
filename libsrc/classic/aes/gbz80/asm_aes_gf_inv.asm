; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; A -> A. a^254 by the addition chain
; 1, 2, 3, 6, 7, 14, 15, 30, 60, 120, 240, 254.
; Eleven multiplies. Zero returns zero and does not push.
; Preserves HL for the caller. Under that push, L keeps a
; and H keeps a^14, so asm_aes_gf_mul must preserve HL.
;
; gbz80. The chain is straight-line. The multiply core uses
; rrc c. A log/exp table would be 512 bytes of rodata. The
; 256-byte S-box table is the speed path. The core has no IX.

    SECTION code_clib

    PUBLIC  asm_aes_gf_inv
    EXTERN  asm_aes_gf_mul

asm_aes_gf_inv:
    or      a
    ret     z

    push    hl
    ld      h, a
    ld      b, a
    ld      c, a
    call    asm_aes_gf_mul
    ld      l, h
    ld      h, a
    ld      b, h
    ld      c, l
    call    asm_aes_gf_mul
    ld      b, a
    ld      c, a
    call    asm_aes_gf_mul
    ld      b, a
    ld      c, l
    call    asm_aes_gf_mul
    ld      b, a
    ld      c, a
    call    asm_aes_gf_mul
    ld      h, a
    ld      b, a
    ld      c, l
    call    asm_aes_gf_mul
    ld      b, a
    ld      c, a
    call    asm_aes_gf_mul
    ld      b, a
    ld      c, a
    call    asm_aes_gf_mul
    ld      b, a
    ld      c, a
    call    asm_aes_gf_mul
    ld      b, a
    ld      c, a
    call    asm_aes_gf_mul
    ld      b, a
    ld      c, h
    call    asm_aes_gf_mul
    pop     hl
    ret
