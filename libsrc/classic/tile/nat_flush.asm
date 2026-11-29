; Native backends, flush slot: the art is read straight from the caller's
; table, so there is nothing to hand over. Returns hl = 0.

    SECTION code_clib
    PUBLIC  __tile_nat_flush

__tile_nat_flush:
    ld      hl,0
    ret
