;       80cc runtime support
;
;       Load a four-byte frame slot (--opt-code-size).
;
;       enter: HL = offset of the slot from the caller's SP, plus 2 for the
;                   return address this call pushed
;       exit:  DE = high word, HL = low word, BC = low word
;              A is not touched; the flags are
;
;       Written with the 8080 subset only (z80asm maps it onto every CPU),
;       so the same routine serves them all. At the call site it is
;       `ld hl,N; call l_80cc_load32` (6 bytes) against 11 for the
;       `ld hl,N; add hl,sp` and four byte moves it replaces.

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_80cc_load32

.l_80cc_load32
    add hl,sp
    ld c,(hl)
    inc hl
    ld b,(hl)
    inc hl
    ld e,(hl)
    inc hl
    ld d,(hl)
    ld h,b
    ld l,c
    ret
