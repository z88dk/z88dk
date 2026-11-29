; void tile_map(uint8_t x, uint8_t y, uint8_t w, uint8_t h,
;               const uint8_t *map, uint16_t stride)
;
; Draw a w x h rectangle of ids at (x,y). map is the first id and stride the
; bytes between rows. Only cells that differ from the shadow are drawn, and id
; 255 leaves a cell alone. No clipping: the rectangle must be on screen.
; Not reentrant.

    SECTION code_clib
    PUBLIC  tile_map_callee
    PUBLIC  _tile_map_callee

    EXTERN  __tile_shadow
    EXTERN  __tile_cols
    EXTERN  __tile_vec

tile_map_callee:
_tile_map_callee:
    pop     hl                  ; return address
    pop     de                  ; stride
    ld      (m_stride),de
    pop     de                  ; map
    ld      (m_src),de
    pop     de
    ld      a,e
    ld      (m_h),a
    pop     de
    ld      a,e
    ld      (m_w),a
    pop     de
    ld      a,e
    ld      (m_y),a
    pop     de
    ld      a,e
    ld      (m_x),a
    push    hl                  ; return address stays under us

    ; shadow row pointer = shadow + y * cols + x
    ld      a,(__tile_cols)
    ld      e,a
    ld      d,0
    ld      hl,0
    ld      a,(m_y)
    and     a
    jr      z,ydone
ymul:
    add     hl,de
    dec     a
    jr      nz,ymul
ydone:
    ld      a,(m_x)
    ld      e,a
    ld      d,0
    add     hl,de
    ld      de,(__tile_shadow)
    add     hl,de
    ld      (m_sh),hl

row_loop:
    ld      a,(m_h)
    and     a
    ret     z
    ld      a,(m_w)
    and     a
    jr      z,next_row
    ld      b,a
    ld      hl,(m_sh)
    ld      de,(m_src)
cell_loop:
    ld      a,(de)
    cp      (hl)
    jr      nz,changed
next_cell:
    inc     hl
    inc     de
    djnz    cell_loop
next_row:
    ld      a,(__tile_cols)
    ld      e,a
    ld      d,0
    ld      hl,(m_sh)
    add     hl,de
    ld      (m_sh),hl
    ld      hl,(m_src)
    ld      de,(m_stride)
    add     hl,de
    ld      (m_src),hl
    ld      hl,m_y
    inc     (hl)
    ld      hl,m_h
    dec     (hl)
    jr      row_loop

changed:
    cp      255
    jr      z,next_cell
    ld      (hl),a
    push    hl
    push    de
    push    bc
    ld      a,(m_w)
    sub     b                   ; cells done on this row
    ld      c,a
    ld      a,(m_x)
    add     a,c
    ld      c,a                 ; c = x
    ld      a,(m_y)
    ld      b,a                 ; b = y
    ld      a,(de)              ; the id
    ld      e,a
    ld      d,0                 ; the backend takes a 16 bit id in de
    call    __tile_vec
    pop     bc
    pop     de
    pop     hl
    jr      next_cell

    SECTION bss_clib

m_x:        defb    0
m_y:        defb    0
m_w:        defb    0
m_h:        defb    0
m_sh:       defw    0
m_src:      defw    0
m_stride:   defw    0
