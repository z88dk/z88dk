; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; SubBytes. Sixteen bytes through the sbox. HL comes back.
;
; 8085. The caller-cleanup shim uses ld de,sp+n / ld hl,(de)
; while DE is dead. LDSI is unsigned, so the mix frame opens
; with ld hl,-4 / add hl,sp. Mix is xor and xtime. rl de and
; sra hl are not that step. DE walks the round keys.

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
