; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; A -> A. a^254 by six squarings. Zero returns zero without a push.
; Preserves HL. Destroys BC and DE.
;
; 8085. jr assembles as jp. add a,a is the xtime shift.
; rl de rotates DE left through carry. sra hl is an
; arithmetic shift of HL. The byte step uses neither.

    SECTION code_clib

    PUBLIC  asm_aes_gf_inv
    EXTERN  asm_aes_gf_mul

asm_aes_gf_inv:
    or      a
    ret     z

    push    hl
    ld      b, a
    ld      c, a
    call    asm_aes_gf_mul
    ld      e, a
    ld      d, a
    ld      c, 6
aes_inv_loop:
    push    bc
    push    de
    ld      b, e
    ld      c, e
    call    asm_aes_gf_mul
    pop     de
    ld      e, a
    push    de
    ld      b, d
    ld      c, e
    call    asm_aes_gf_mul
    pop     de
    ld      d, a
    pop     bc
    dec     c
    jr      nz, aes_inv_loop

    ld      a, d
    pop     hl
    ret
