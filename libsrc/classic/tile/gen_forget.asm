; Generic console backend, slot 12: forget the colour last given to the
; console, so the next cell drawn sets ink and paper again.

    SECTION code_clib
    PUBLIC  __tile_gen_forget

    EXTERN  __tile_curvalid

__tile_gen_forget:
    xor     a
    ld      (__tile_curvalid),a
    ret
