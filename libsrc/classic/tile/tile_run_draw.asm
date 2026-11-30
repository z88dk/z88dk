; The run slot for a backend that has no run of its own: draw each cell of the
; run through the draw slot.
;
; enter: hl = n 16 bit ids, a = n (1..255), c = x of the first, b = y
; May destroy every register, as the slot allows.

    SECTION code_tile
    PUBLIC  __tile_run_draw

    EXTERN  __tile_vec

__tile_run_draw:
run_loop:
    push    af
    push    hl
    push    bc
    ld      e,(hl)
    inc     hl
    ld      d,(hl)
    call    __tile_vec          ; draw: de = id, c = x, b = y
    pop     bc
    pop     hl
    pop     af
    inc     hl
    inc     hl
    inc     c
    dec     a
    jr      nz,run_loop
    ret
