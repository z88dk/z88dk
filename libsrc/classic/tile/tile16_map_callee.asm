; void tile16_map(uint8_t x, uint8_t y, uint8_t w, uint8_t h,
;                 const uint16_t *map, uint16_t stride)
;
; Draw a w x h rectangle of 16 bit ids at (x,y). map is the first id and stride
; the ids (not bytes) between rows. Only cells that differ from the shadow are
; drawn, and id 0xFFFF leaves a cell alone. No clipping: the rectangle must be
; on screen. Each run of changed cells in a row is handed to the backend's run
; slot as one call, the ids read straight from the map. Not reentrant.

    SECTION code_tile
    PUBLIC  tile16_map_callee
    PUBLIC  _tile16_map_callee

    EXTERN  __tile16_shadow
    EXTERN  __tile16_cols
    EXTERN  __tile_vec
    EXTERN  __tile_ox
    EXTERN  __tile_oy

tile16_map_callee:
_tile16_map_callee:
    pop     hl                  ; return address
    pop     de                  ; stride, in ids
    ex      de,hl
    add     hl,hl               ; in bytes
    ld      (m_stride),hl
    ex      de,hl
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

    ; shadow row pointer = shadow + (y * cols + x) * 2
    ld      a,(__tile16_cols)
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
    add     hl,hl
    ld      de,(__tile16_shadow)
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
    inc     de
    inc     hl
    ld      a,(de)
    cp      (hl)
    jr      nz,diff_hi
    inc     de
    inc     hl
    djnz    find
next_row:
    ld      a,(__tile16_cols)
    ld      e,a
    ld      d,0
    ld      hl,(m_sh)
    add     hl,de
    add     hl,de               ; two bytes a cell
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

diff_hi:
    dec     de                  ; back to the start of the cell
    dec     hl
diff:
    ld      a,(de)
    inc     a
    jr      nz,start
    inc     de
    ld      a,(de)
    dec     de
    inc     a
    jr      nz,start
    inc     de                  ; 0xFFFF: leave the cell alone
    inc     de
    inc     hl
    inc     hl
    djnz    find
    jp      next_row

start:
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
    jr      nz,cdiff
    inc     de
    inc     hl
    ld      a,(de)
    cp      (hl)
    dec     de
    dec     hl
    jr      z,counted           ; already on screen
cdiff:
    ld      a,(de)
    inc     a
    jr      nz,cadd
    inc     de
    ld      a,(de)
    dec     de
    inc     a
    jr      z,counted           ; 0xFFFF
cadd:
    inc     c
    inc     hl
    inc     hl
    inc     de
    inc     de
    djnz    count
counted:
    ld      (r_esh),hl          ; where the scan resumes
    ld      (r_esrc),de
    ld      a,b
    ld      (r_left),a
    ld      a,c
    ld      (r_n),a
    ; the shadow takes the new ids: 2 * n bytes
    ld      l,c
    ld      h,0
    add     hl,hl
    ld      b,h
    ld      c,l
    ld      hl,(r_src)
    ld      de,(r_sh)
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
    ld      hl,(r_src)          ; the ids are already words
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
