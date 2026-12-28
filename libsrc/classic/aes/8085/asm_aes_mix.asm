; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; Four columns. HL comes back as the block base.
;
; 8085. The caller-cleanup shim uses ld de,sp+n / ld hl,(de)
; while DE is dead. LDSI is unsigned, so the mix frame opens
; with ld hl,-4 / add hl,sp. Mix is xor and xtime. rl de and
; sra hl are not that step. DE walks the round keys.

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
