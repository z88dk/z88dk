; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; Table S-box. A in, A out. HL is preserved. DE is free.

    SECTION code_clib

    PUBLIC  asm_aes_sbox_tab
    EXTERN  aes_sbox_table

asm_aes_sbox_tab:
    push    hl
    ld      l, a
    ld      h, 0
    ld      de, aes_sbox_table
    add     hl, de
    ld      a, (hl)
    pop     hl
    ret
