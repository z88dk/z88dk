; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; SubBytes. Sixteen bytes through the sbox. HL comes back.
;
; 8080. ld hl,sp+n is ld hl,nn / add hl,sp and writes C.
; djnz is dec b / jp nz. (hl+) and (de+) are the byte plus
; the increment. DE walks the round keys.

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
