; Copyright (c) December 2026 Phillip Stevens (feilipu), MIT.
;
; Table inverse S-box. A in, A out. HL is preserved. DE is free.

    SECTION code_clib

    PUBLIC  asm_aes_invsbox_tab
    EXTERN  aes_invsbox_table

asm_aes_invsbox_tab:
    push    hl
    ld      l, a
    ld      h, 0
    ld      de, aes_invsbox_table
    add     hl, de
    ld      a, (hl)
    pop     hl
    ret
