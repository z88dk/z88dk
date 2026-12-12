; sccz80 crt0 library - gbz80 version
; Push the 8 bytes at (hl), leaving __i64_acc alone
; Same stack image as l_i64_load followed by l_i64_push
;
; uses  : bc, de, hl

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_80cc_i64_loadpush

l_80cc_i64_loadpush:
    pop     de
    ld      bc,7
    add     hl,bc
    ld      b,(hl)
    dec     hl
    ld      c,(hl)
    push    bc
    dec     hl
    ld      b,(hl)
    dec     hl
    ld      c,(hl)
    push    bc
    dec     hl
    ld      b,(hl)
    dec     hl
    ld      c,(hl)
    push    bc
    dec     hl
    ld      b,(hl)
    dec     hl
    ld      c,(hl)
    push    bc
    push    de
    ret
