; void tile_map(uint8_t x, uint8_t y, uint8_t w, uint8_t h,
;               const uint8_t *map, uint16_t stride)
;
; Draw a w x h rectangle of ids at (x,y). map is the first id and stride the
; bytes between rows. Only cells that differ from the shadow are drawn, and id
; 255 leaves a cell alone. No clipping: the rectangle must be on screen.
; Each run of changed cells in a row is handed to the backend's run slot as
; one call (a long run is split at RUN_MAX). Not reentrant.

    SECTION code_tile
    PUBLIC  tile_map_callee
    PUBLIC  _tile_map_callee

    EXTERN  __tile_shadow
    EXTERN  __tile_cols
    EXTERN  __tile_vec
    EXTERN  __tile_ox
    EXTERN  __tile_oy

    defc    RUN_MAX = 80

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
    ld      b,a                 ; cells left on the row
    ld      hl,(m_sh)
    ld      de,(m_src)
find:                           ; skip the cells that need no drawing
    ld      a,(de)
    cp      (hl)
    jr      nz,diff
skip:
    inc     hl
    inc     de
    djnz    find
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

diff:
    cp      255
    jr      z,skip
    ; a run starts here: hl = shadow, de = map, b = cells left (at least 1)
    ld      a,(m_w)
    sub     b
    ld      c,a
    ld      a,(m_x)
    add     a,c
    ld      (r_x),a             ; x of the first cell
    ld      (r_sh),hl
    ld      (r_src),de
    ld      c,0                 ; c = cells in the run
count:
    ld      a,(de)
    cp      (hl)
    jr      z,counted
    cp      255
    jr      z,counted
    inc     c
    inc     hl
    inc     de
    dec     b
    jr      z,counted
    ld      a,c
    cp      RUN_MAX
    jr      nz,count
counted:
    ld      (r_esh),hl          ; where the scan resumes
    ld      (r_esrc),de
    ld      a,b
    ld      (r_left),a
    ld      a,c
    ld      (r_n),a
    ; ids to words, in the run buffer
    ld      hl,(r_src)
    ld      de,run_buf
    ld      b,c
widen:
    ld      a,(hl)
    ld      (de),a
    inc     de
    xor     a
    ld      (de),a
    inc     de
    inc     hl
    djnz    widen
    ; the shadow takes the new ids
    ld      hl,(r_src)
    ld      de,(r_sh)
    ld      b,0
    ldir
    ld      hl,__tile_oy        ; the cells on the screen
    ld      a,(m_y)
    add     a,(hl)
    ld      b,a
    ld      hl,__tile_ox
    ld      a,(r_x)
    add     a,(hl)
    ld      c,a
    ld      a,(r_n)
    ld      hl,run_buf
    call    __tile_vec+18       ; run
    ld      hl,(r_esh)
    ld      de,(r_esrc)
    ld      a,(r_left)
    ld      b,a
    and     a
    jp      nz,find
    jp      next_row

    SECTION bss_tile

m_x:        defb    0
m_y:        defb    0
m_w:        defb    0
m_h:        defb    0
m_sh:       defw    0
m_src:      defw    0
m_stride:   defw    0
r_x:        defb    0
r_n:        defb    0
r_left:     defb    0
r_sh:       defw    0
r_src:      defw    0
r_esh:      defw    0
r_esrc:     defw    0
run_buf:    defs    RUN_MAX * 2
