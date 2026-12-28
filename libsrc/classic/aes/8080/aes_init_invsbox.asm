; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; Inverse S-box by permutation: inv[sbox[i]] = i. Calls
; aes_init_sbox when the forward ready byte is clear. A second
; call writes the same bytes. This file does not call asm_aes_invsbox.

    SECTION code_clib

    PUBLIC  aes_init_invsbox
    PUBLIC  _aes_init_invsbox
    EXTERN  aes_init_sbox
    EXTERN  aes_sbox_ready
    EXTERN  aes_sbox_table

aes_init_invsbox:
_aes_init_invsbox:
    ld      a, (aes_sbox_ready)
    or      a
    call    z, aes_init_sbox
    ld      hl, aes_sbox_table
    ld      de, aes_invsbox_table
    ld      bc, 0
aes_init_inv_loop:
    ld      a, (hl)
    inc     hl
    push    hl
    push    de
    ld      l, a
    ld      h, 0
    add     hl, de
    ld      (hl), c
    pop     de
    pop     hl
    inc     c
    djnz    aes_init_inv_loop
    ld      a, 1
    ld      (aes_invsbox_ready), a
    ret

    SECTION bss_clib

    PUBLIC  aes_invsbox_table
    PUBLIC  _aes_invsbox_table
    PUBLIC  aes_invsbox_ready

aes_invsbox_table:
_aes_invsbox_table:
    defs    256

aes_invsbox_ready:
    defs    1

IF __CLASSIC
    PUBLIC  ___aes_init_invsbox
    defc    ___aes_init_invsbox = aes_init_invsbox
    PUBLIC  ___aes_invsbox_table
    defc    ___aes_invsbox_table = aes_invsbox_table
ENDIF
