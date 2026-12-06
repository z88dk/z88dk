;       80cc runtime support
;
;       Store a four-byte frame slot (--opt-code-size).
;
;       enter: HL = offset of the slot from the caller's SP, plus 2 for the
;                   return address this call pushed
;              DE = high word, BC = low word (the 80cc DEHL cache invariant)
;       exit:  DE and BC unchanged, HL is not meaningful
;
;       8080 subset only, like l_80cc_load32. At the call site it is
;       `ld hl,N; call l_80cc_store32` (6 bytes) against 11 inline.

SECTION code_clib
SECTION code_l_sccz80

PUBLIC  l_80cc_store32

.l_80cc_store32
    add hl,sp
    ld (hl),c
    inc hl
    ld (hl),b
    inc hl
    ld (hl),e
    inc hl
    ld (hl),d
    ret
