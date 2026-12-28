; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; Fill the 256-byte forward S-box from asm_aes_sbox, then set the
; ready byte. A second call writes the same bytes. The table lives
; in this file, so a lookup pulls the filler with it.

    SECTION code_clib

    PUBLIC  aes_init_sbox
    PUBLIC  _aes_init_sbox
    EXTERN  asm_aes_sbox

aes_init_sbox:
_aes_init_sbox:
    ld      hl, aes_sbox_table
    ld      bc, 0
aes_init_sbox_loop:
    push    bc
    push    hl
    ld      a, c
    call    asm_aes_sbox
    pop     hl
    ld      (hl), a
    inc     hl
    pop     bc
    inc     c
    djnz    aes_init_sbox_loop
    ld      a, 1
    ld      (aes_sbox_ready), a
    ret

    SECTION bss_clib

    PUBLIC  aes_sbox_table
    PUBLIC  _aes_sbox_table
    PUBLIC  aes_sbox_ready

aes_sbox_table:
_aes_sbox_table:
    defs    256

aes_sbox_ready:
    defs    1

IF __CLASSIC
    PUBLIC  ___aes_init_sbox
    defc    ___aes_init_sbox = aes_init_sbox
    PUBLIC  ___aes_sbox_table
    defc    ___aes_sbox_table = aes_sbox_table
ENDIF
