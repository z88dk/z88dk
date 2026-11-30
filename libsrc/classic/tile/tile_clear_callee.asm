; void tile_clear(uint16_t id)
;
; Forget the screen and fill every cell of the engine's rectangle with a tile:
; the way to start from a known screen, and to cover what a hardware tilemap
; holds that the program has not drawn (its map is not cleared by anything).
; Whichever front end was started last, and at the origin tile_set_origin gave.
; An id the front end cannot draw (above 254 for tile_init, 0xFFFF) does nothing.

    SECTION code_clib
    PUBLIC  tile_clear_callee
    PUBLIC  _tile_clear_callee
    PUBLIC  asm_tile_clear

    EXTERN  __tile_wide
    EXTERN  __tile_cols
    EXTERN  __tile_rows
    EXTERN  __tile16_cols
    EXTERN  __tile16_rows
    EXTERN  asm_tile_put
    EXTERN  asm_tile16_put
    EXTERN  asm_tile_invalidate
    EXTERN  asm_tile16_invalidate

tile_clear_callee:
_tile_clear_callee:
    pop     hl                  ; return address
    pop     de                  ; id
    push    hl

; enter: de = id
asm_tile_clear:
    ld      (c_id),de
    ld      a,(__tile_wide)
    and     a
    jr      nz,wide
    ld      a,d
    and     a
    ret     nz                  ; not an 8 bit id
    ld      a,(__tile_cols)
    ld      (c_cols),a
    ld      a,(__tile_rows)
    ld      (c_rows),a
    call    asm_tile_invalidate
    jr      fill
wide:
    ld      a,(__tile16_cols)
    ld      (c_cols),a
    ld      a,(__tile16_rows)
    ld      (c_rows),a
    call    asm_tile16_invalidate
fill:
    xor     a
    ld      (c_y),a
y_loop:
    ld      a,(c_y)
    ld      hl,c_rows
    cp      (hl)
    ret     nc                  ; all the rows
    xor     a
    ld      (c_x),a
x_loop:
    ld      a,(c_x)
    ld      hl,c_cols
    cp      (hl)
    jr      nc,next_row
    ld      c,a
    ld      a,(c_y)
    ld      b,a
    ld      a,(__tile_wide)
    and     a
    jr      nz,put16
    ld      a,(c_id)
    call    asm_tile_put        ; a = id, c = x, b = y
    jr      cell_done
put16:
    ld      de,(c_id)
    call    asm_tile16_put      ; de = id, c = x, b = y
cell_done:
    ld      hl,c_x
    inc     (hl)
    jr      x_loop
next_row:
    ld      hl,c_y
    inc     (hl)
    jr      y_loop

    SECTION bss_clib

c_id:       defw    0
c_cols:     defb    0
c_rows:     defb    0
c_x:        defb    0
c_y:        defb    0
