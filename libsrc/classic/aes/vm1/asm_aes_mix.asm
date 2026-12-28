; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; Four columns. HL comes back as the block base.
;
; VM1. ld hl,sp+n is ld hl,nn / add hl,sp. djnz is
; dec b / jp nz. $18 is sub hl,de. DE walks the round keys.
; The core has no index register.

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
