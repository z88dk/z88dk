; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; Four columns. HL comes back as the block base.
;
; 8080. ld hl,sp+n is ld hl,nn / add hl,sp and writes C.
; djnz is dec b / jp nz. (hl+) and (de+) are the byte plus
; the increment. DE walks the round keys.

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
