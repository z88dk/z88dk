; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; Four columns. HL comes back as the block base.
;
; gbz80. add sp,n opens and closes the mix frame.
; ld hl,sp+n is native. Both force Z to 0. (hl+) and (hl-)
; on A are native. djnz is dec b / jr nz. Pair copies are
; ld de,hl. DE walks the round keys.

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
