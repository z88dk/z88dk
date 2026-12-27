; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; Four columns. HL comes back as the block base.
;
; Z80 family, also assembled for z180, z80n, ez80, rabbit,
; kc160, and ixiy. ld hl,sp+n is ld hl,nn / add hl,sp.
; djnz is native. DE walks the round keys. The core does
; not use IX.

    SECTION code_clib

    PUBLIC  asm_aes_mix
    EXTERN  asm_aes_mixcol

asm_aes_mix:
    push    hl
    call    asm_aes_mixcol
    call    asm_aes_mixcol
    call    asm_aes_mixcol
    call    asm_aes_mixcol
    pop     hl
    ret
