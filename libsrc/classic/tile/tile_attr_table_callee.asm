; void tile_attr_table(const uint8_t *table, uint16_t first, uint16_t n)
;
; Give ids first..first+n-1 a colour: table[id - first] = ink | paper << 4,
; conio colour numbers, owned by the caller. The colour is set only when it
; differs from the last cell drawn. An id outside the range, or a null table
; (the default), leaves the colour alone. The generic console backend's ids
; are characters, so a range that does not fit in a byte registers nothing.

    SECTION code_clib
    PUBLIC  tile_attr_table_callee
    PUBLIC  _tile_attr_table_callee
    PUBLIC  asm_tile_attr_table

    EXTERN  __tile_attrs
    EXTERN  __tile_attr_first
    EXTERN  __tile_attr_n
    EXTERN  __tile_vec

tile_attr_table_callee:
_tile_attr_table_callee:
    pop     hl                  ; return address
    pop     de                  ; n
    pop     bc                  ; first
    ex      (sp),hl             ; hl = table, return address back
    ld      a,d
    or      b
    jr      z,asm_tile_attr_table
    ld      hl,0                ; first or n does not fit in a byte: no table
    ld      e,l
    ld      c,l

; enter: hl = table, c = first id, e = n
asm_tile_attr_table:
    ld      (__tile_attrs),hl
    ld      a,c
    ld      (__tile_attr_first),a
    ld      a,e
    ld      (__tile_attr_n),a
    jp      __tile_vec+12       ; re-registering forgets the colour
