; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; SubBytes. Sixteen bytes through the sbox. HL comes back.
;
; gbz80. add sp,n opens and closes the mix frame.
; ld hl,sp+n is native. Both force Z to 0. (hl+) and (hl-)
; on A are native. djnz is dec b / jr nz. Pair copies are
; ld de,hl. DE walks the round keys.

    SECTION code_clib

IFDEF AES_TAB
    PUBLIC  asm_aes_subbytes_tab
    EXTERN  asm_aes_sbox_tab
    MACRO AES_SBOX
    call    asm_aes_sbox_tab
    ENDM
asm_aes_subbytes_tab:
ELSE
    PUBLIC  asm_aes_subbytes
    EXTERN  asm_aes_sbox
    MACRO AES_SBOX
    call    asm_aes_sbox
    ENDM
asm_aes_subbytes:
ENDIF
    push    hl
    ld      b, 16
aes_sub_b:
    push    bc
    ld      a, (hl)
    AES_SBOX
    ld      (hl+), a
    pop     bc
    djnz    aes_sub_b
    pop     hl
    ret
