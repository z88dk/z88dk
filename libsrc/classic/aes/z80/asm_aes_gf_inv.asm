; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; A -> A. a^254 by the addition chain
; 1, 2, 3, 6, 7, 14, 15, 30, 60, 120, 240, 254.
; Eleven multiplies. Zero returns zero and does not push.
; Preserves HL for the caller. Under that push, L keeps a
; and H keeps a^14, so asm_aes_gf_mul must preserve HL.
;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. The counted loop was thirteen multiplies
; and 36 bytes (48 on the Rabbit 4000). This chain is 64
; bytes, 91 on the Rabbit 4000, and the 256-value bundle is
; still faster there. Extended Euclid matched this chain and
; took about twice the cycles, using scratch this core does
; not put in BSS. A log/exp table is 512 bytes of rodata.
; The 256-byte S-box table is the speed path.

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
