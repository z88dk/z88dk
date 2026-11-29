; void tile_attr_table(const uint8_t *table, uint8_t first, uint8_t n)
;
; Give ids first..first+n-1 a colour: table[id - first] = ink | paper << 4,
; conio colour numbers, owned by the caller. The colour is set only when it
; differs from the last cell drawn. An id outside the range, or a null table
; (the default), leaves the colour alone.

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
    pop     de                  ; n (e)
    pop     bc                  ; first (c)
    ex      (sp),hl             ; hl = table, return address back
    ld      b,e                 ; b = n

; enter: hl = table, c = first id, b = n
asm_tile_attr_table:
    ld      (__tile_attrs),hl
    ld      a,c
    ld      (__tile_attr_first),a
    ld      a,b
    ld      (__tile_attr_n),a
    jp      __tile_vec+12       ; re-registering forgets the colour
